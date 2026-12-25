#include "ui/parts/song_row.h"

#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/cover.h"
#include "ui/parts/time_text.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kHeight = 56;
constexpr int kCover = 44;
constexpr int kAlbum = 170;
constexpr int kNumber = 24;
constexpr int kLength = 40;
/// Under this width the album makes room for the song.
constexpr int kAlbumFrom = 560;
constexpr int kCorner = 10;
constexpr int kRestMs = 150;

} // namespace

SongRow::SongRow(services::Covers& covers, const core::Song& song, Look look, int number, QWidget* parent)
    : QWidget(parent)
    , m_song(song)
    , m_actions(new QHBoxLayout)
    , m_title(new tk::ui::ElidedLabel(song.title))
    , m_artists(new tk::ui::ElidedLabel(song.artistNames()))
{
    using namespace tk::ui;
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setAccessibleName(tr("Play %1 by %2").arg(song.title, song.artistNames()));

    setRole(m_title, Role::BodyStrong);
    setRole(m_artists, Role::Small);
    setTone(m_artists, Tone::Muted);
    auto* words = new QVBoxLayout;
    words->setSpacing(gap::tight());
    words->addStretch();
    words->addWidget(m_title);
    words->addWidget(m_artists);
    words->addStretch();

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(gap::related(), gap::small(), gap::related(), gap::small());
    row->setSpacing(gap::items());
    if (look == Look::Numbered || look == Look::Ranked) {
        auto* place = new NumberLabel(QString::number(number), Role::Body);
        setTone(place, Tone::Muted);
        place->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        place->setMinimumWidth(scaled(kNumber));
        row->addWidget(place);
    }
    if (look != Look::Numbered) {
        auto* cover = new Cover(covers, kCover);
        cover->setCover(song.cover);
        row->addWidget(cover);
    }
    row->addLayout(words, 1);
    if (look == Look::Wide || look == Look::Ranked) {
        m_album = new ElidedLabel(song.album.name);
        setRole(m_album, Role::Small);
        setTone(m_album, Tone::Muted);
        m_album->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
        m_album->setFixedWidth(scaled(kAlbum));
        row->addWidget(m_album);
        connect(notifier(), &StyleNotifier::scaleChanged, this, &SongRow::placeAlbum);
    }
    m_actions->setSpacing(gap::tight());
    row->addLayout(m_actions);
    if (look != Look::Narrow) {
        auto* length =
            new NumberLabel(song.length.count() > 0 ? timeText(song.length) : QString(), Role::Small);
        setTone(length, Tone::Muted);
        length->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        length->setMinimumWidth(scaled(kLength));
        row->addWidget(length);
    }
}

SongRow::~SongRow()
{
    // A child that has the focus gives it up while it is deleted, when this is no row any more.
    disconnect(qApp, nullptr, this, nullptr);
}

QSize SongRow::sizeHint() const
{
    return {QWidget::sizeHint().width(), minimumSizeHint().height()};
}

QSize SongRow::minimumSizeHint() const
{
    return {0, std::max(tk::ui::scaled(kHeight), QWidget::minimumSizeHint().height())};
}

void SongRow::setCurrent(bool current)
{
    if (current != m_current) {
        m_current = current;
        tk::ui::setTone(m_title, current ? tk::ui::Tone::Accent : tk::ui::Tone::Text);
        update();
    }
}

void SongRow::setLine(const QString& line)
{
    m_artists->setText(line);
}

void SongRow::setTrouble(const QString& trouble)
{
    m_artists->setText(trouble);
    tk::ui::setTone(m_artists, tk::ui::Tone::Warning);
    tk::ui::setTone(m_title, tk::ui::Tone::Muted);
}

void SongRow::addAction(QWidget* action)
{
    action->setCursor(Qt::ArrowCursor);
    m_actions->addWidget(action);
}

void SongRow::addQuietAction(QWidget* action)
{
    addAction(action);
    m_quiet = action;
    QSizePolicy policy = action->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    action->setSizePolicy(policy);
    connect(qApp, &QApplication::focusChanged, this, &SongRow::showQuiet);
    showQuiet();
}

void SongRow::showQuiet()
{
    if (m_quiet != nullptr) {
        const QWidget* focus = QApplication::focusWidget();
        m_quiet->setVisible(m_hover || (focus != nullptr && isAncestorOf(focus)));
    }
}

void SongRow::addGrip(QWidget* grip)
{
    static_cast<QHBoxLayout*>(layout())->insertWidget(0, grip);
}

void SongRow::addMenu(QWidget* opener)
{
    opener->setCursor(Qt::ArrowCursor);
    layout()->addWidget(opener);
}

void SongRow::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    placeAlbum();
}

void SongRow::placeAlbum()
{
    if (m_album != nullptr) {
        m_album->setVisible(!m_song.album.name.isEmpty() && width() >= tk::ui::scaled(kAlbumFrom));
    }
}

void SongRow::paintEvent(QPaintEvent* /*event*/)
{
    const tk::ui::Tokens& t = tk::ui::tokens();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (m_current) {
        p.setBrush(t.accentSoft);
    } else if (m_pressed) {
        p.setBrush(t.pressed);
    } else if (m_hover) {
        p.setBrush(t.hover);
    } else {
        return;
    }
    p.drawRoundedRect(QRectF(rect()), kCorner, kCorner);
}

void SongRow::enterEvent(QEnterEvent* event)
{
    QWidget::enterEvent(event);
    m_hover = true;
    showQuiet();
    update();
    QTimer::singleShot(kRestMs, this, [this] {
        if (m_hover) {
            Q_EMIT hinted();
        }
    });
}

void SongRow::leaveEvent(QEvent* event)
{
    QWidget::leaveEvent(event);
    m_hover = false;
    showQuiet();
    update();
}

void SongRow::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_pressed = true;
        update();
    }
}

void SongRow::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !m_pressed) {
        return;
    }
    m_pressed = false;
    update();
    if (rect().contains(event->position().toPoint())) {
        Q_EMIT clicked();
    }
}

void SongRow::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        Q_EMIT clicked();
    } else {
        QWidget::keyPressEvent(event);
    }
}

} // namespace olivia::ui
