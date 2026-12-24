#include "ui/parts/lyrics_view.h"

#include "services/player/player.h"
#include "tk/ui/style.h"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::ui {

namespace {

/// Text size and the room between two lines, in px at the base text size.
constexpr int kText = 27;
constexpr int kGap = 16;
/// The same in a low window.
constexpr int kTextLow = 21;
constexpr int kGapLow = 12;
constexpr int kLowBelow = 330;
/// The lines fade out over this share of the height at each end.
constexpr double kFade = 0.18;
constexpr double kOthers = 0.74;
constexpr int kMove = 320;
constexpr auto kLooksFor = 4s;
/// A line for the parts without words.
const QString kNoWords = u"\u266A"_s;

const QString& shownWords(const core::LyricsLine& line)
{
    return line.words.isEmpty() ? kNoWords : line.words;
}

} // namespace

LyricsView::LyricsView(services::Player& player, QWidget* parent)
    : QWidget(parent)
    , m_player(player)
{
    setObjectName(u"lyricsView"_s);
    setAccessibleName(tr("Lyrics"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMouseTracking(true);
    m_looking.setSingleShot(true);
    m_looking.setInterval(kLooksFor);
    connect(&m_looking, &QTimer::timeout, this, [this] { moveTo(topFor(m_current)); });
    connect(&m_moving, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& value) { setTop(value.toInt()); });
    m_moving.setEasingCurve(QEasingCurve::OutCubic);
    connect(&player, &services::Player::positionChanged, this, &LyricsView::follow);
}

LyricsView::~LyricsView() = default;

QSize LyricsView::sizeHint() const
{
    return {tk::ui::scaled(kText) * 12, tk::ui::scaled(kText) * 12};
}

QSize LyricsView::minimumSizeHint() const
{
    return {tk::ui::scaled(kText) * 4, tk::ui::scaled(kText) * 2};
}

void LyricsView::setLyrics(const core::Lyrics& lyrics)
{
    m_lyrics = lyrics;
    m_current = lineAt(m_lyrics, m_player.position());
    m_under = -1;
    m_looking.stop();
    m_moving.stop();
    measure();
}

void LyricsView::measure()
{
    const bool low = height() < tk::ui::scaled(kLowBelow);
    QFont words = tk::ui::font(tk::ui::Role::Display);
    words.setPixelSize(tk::ui::scaled(low ? kTextLow : kText));
    if (words != font()) {
        setFont(words);
    }
    const QFontMetrics metrics(words);
    const int between = tk::ui::scaled(low ? kGapLow : kGap);
    m_places.clear();
    int top = 0;
    for (const core::LyricsLine& line : std::as_const(m_lyrics.lines)) {
        const int tall = metrics
                             .boundingRect(QRect(0, 0, std::max(1, contentsRect().width()), QWIDGETSIZE_MAX),
                                           Qt::TextWordWrap, shownWords(line))
                             .height();
        m_places.append({top, tall});
        top += tall + between;
    }
    m_top = topFor(m_current);
    update();
}

int LyricsView::topFor(qsizetype line) const
{
    if (m_places.isEmpty()) {
        return 0;
    }
    const auto [top, tall] = m_places.at(std::max<qsizetype>(line, 0));
    return top + (tall / 2) - (height() / 2);
}

void LyricsView::follow()
{
    const qsizetype now = lineAt(m_lyrics, m_player.position());
    if (now == m_current) {
        return;
    }
    m_current = now;
    if (!m_looking.isActive()) {
        moveTo(topFor(now));
    }
    update();
}

void LyricsView::moveTo(int top)
{
    m_moving.stop();
    const int takes = tk::ui::duration(kMove);
    if (takes == 0 || !isVisible()) {
        setTop(top);
        return;
    }
    m_moving.setDuration(takes);
    m_moving.setStartValue(m_top);
    m_moving.setEndValue(top);
    m_moving.start();
}

void LyricsView::setTop(int top)
{
    m_top = top;
    update();
}

QRect LyricsView::boxOf(qsizetype line) const
{
    const auto [top, tall] = m_places.at(line);
    return {contentsRect().left(), top - m_top, contentsRect().width(), tall};
}

qsizetype LyricsView::lineUnder(const QPoint& point) const
{
    for (qsizetype i = 0; i < m_places.size(); ++i) {
        if (boxOf(i).contains(point)) {
            return i;
        }
    }
    return -1;
}

void LyricsView::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    const tk::ui::Tokens& colours = tk::ui::tokens();
    for (qsizetype i = 0; i < m_places.size(); ++i) {
        const QRect box = boxOf(i);
        if (box.bottom() < 0 || box.top() > height()) {
            continue;
        }
        const double inside = std::min(box.top(), height() - box.bottom()) / (kFade * height());
        const double edge = i == m_current ? 1.0 : std::clamp(inside, 0.0, 1.0);
        const bool bright = i == m_current || i == m_under;
        p.setOpacity(edge * (bright ? 1 : kOthers));
        p.setPen(bright ? colours.text : colours.muted);
        p.drawText(box, Qt::TextWordWrap, shownWords(m_lyrics.lines.at(i)));
    }
}

void LyricsView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    measure();
}

void LyricsView::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::StyleChange) {
        measure();
    }
}

void LyricsView::wheelEvent(QWheelEvent* event)
{
    if (m_places.isEmpty()) {
        return;
    }
    constexpr int kNotch = 120;
    const int turned = event->pixelDelta().isNull()
                           ? event->angleDelta().y() * tk::ui::scaled(kText + kGap) / kNotch
                           : event->pixelDelta().y();
    m_moving.stop();
    m_looking.start();
    setTop(std::clamp(m_top - turned, topFor(0), topFor(m_places.size() - 1)));
    m_under = lineUnder(event->position().toPoint());
    event->accept();
}

void LyricsView::mouseMoveEvent(QMouseEvent* event)
{
    const qsizetype under = lineUnder(event->position().toPoint());
    if (under != m_under) {
        m_under = under;
        setCursor(under >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void LyricsView::mousePressEvent(QMouseEvent* event)
{
    const qsizetype line = lineUnder(event->position().toPoint());
    if (event->button() != Qt::LeftButton || line < 0) {
        QWidget::mousePressEvent(event);
        return;
    }
    m_looking.stop();
    m_player.seek(m_lyrics.lines.at(line).at);
    m_current = line;
    moveTo(topFor(line));
    update();
}

void LyricsView::leaveEvent(QEvent* event)
{
    QWidget::leaveEvent(event);
    m_under = -1;
    update();
}

} // namespace olivia::ui
