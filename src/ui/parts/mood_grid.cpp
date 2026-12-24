#include "ui/parts/mood_grid.h"

#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/dye.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/places.h"

#include <QLinearGradient>
#include <QPainter>
#include <QResizeEvent>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kHeight = 72;
constexpr int kGap = 12;
constexpr int kCorner = 12;
constexpr int kLighter = 112;
/// Neighbours get hues far from each other.
constexpr double kFirstHue = 200;
constexpr double kHueStep = 47;

} // namespace

MoodTile::MoodTile(const QString& name, double hue, QWidget* parent)
    : QAbstractButton(parent)
    , m_hue(hue)
{
    setText(name);
    setAccessibleName(tr("Open %1").arg(name));
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover);
    tk::ui::setRole(this, tk::ui::Role::BodyStrong);
}

MoodTile::~MoodTile() = default;

QSize MoodTile::sizeHint() const
{
    return {0, tk::ui::scaled(kHeight)};
}

void MoodTile::paintEvent(QPaintEvent* /*event*/)
{
    using namespace tk::ui;
    MoodColours colours = moodColours(m_hue);
    if (underMouse()) {
        colours.to = colours.to.lighter(kLighter);
    }
    QLinearGradient run(rect().topLeft(), rect().bottomRight());
    run.setColorAt(0, colours.from);
    run.setColorAt(1, colours.to);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(run);
    p.drawRoundedRect(rect(), kCorner, kCorner);
    p.setPen(colours.ink);
    p.setFont(font());
    const QRect in = rect().marginsRemoved({scaled(14), scaled(12), scaled(14), scaled(12)});
    p.drawText(in, Qt::AlignLeading | Qt::AlignTop,
               fontMetrics().elidedText(text(), Qt::ElideRight, in.width()));
}

MoodGrid::MoodGrid(const Music& music, const QList<core::Card>& moods, int rows, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_rows(rows)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setMoods(moods);
}

MoodGrid::~MoodGrid() = default;

void MoodGrid::setMoods(const QList<core::Card>& moods)
{
    if (moods == m_moods) {
        return;
    }
    m_moods = moods;
    for (MoodTile* tile : std::exchange(m_tiles, {})) {
        tile->hide();
        tile->deleteLater();
    }
    double hue = kFirstHue;
    for (const core::Card& mood : moods) {
        auto* tile = new MoodTile(mood.title, hue, this);
        hue += kHueStep;
        connect(tile, &QAbstractButton::clicked, this, [this, mood] { m_music.places.open(mood); });
        m_tiles.append(tile);
    }
    arrange();
}

void MoodGrid::arrange()
{
    const int count = cardColumns(width()).count;
    const int gap = tk::ui::scaled(kGap);
    const int height = tk::ui::scaled(kHeight);
    int bottom = 0;
    for (int i = 0; i < m_tiles.size(); ++i) {
        const int row = i / count;
        // From edge to edge, whatever is left over by whole pixels.
        const int column = i % count;
        const int x = column * (width() + gap) / count;
        const int side = ((column + 1) * (width() + gap) / count) - gap - x;
        const bool shown = m_rows == 0 || row < m_rows;
        if (shown) {
            m_tiles.at(i)->setGeometry(layoutDirection() == Qt::RightToLeft ? width() - x - side : x,
                                       row * (height + gap), side, height);
            bottom = m_tiles.at(i)->geometry().bottom() + 1;
        }
        m_tiles.at(i)->setVisible(shown);
    }
    if (bottom != m_height) {
        m_height = bottom;
        updateGeometry();
    }
}

void MoodGrid::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (event->size().width() != event->oldSize().width()) {
        arrange();
    }
}

void MoodGrid::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange) {
        QMetaObject::invokeMethod(this, &MoodGrid::arrange, Qt::QueuedConnection);
    }
}

} // namespace olivia::ui
