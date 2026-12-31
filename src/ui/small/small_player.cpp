#include "ui/small/small_player.h"

#include "core/settings/settings.h"
#include "services/playback/playback.h"
#include "tk/ui/style.h"
#include "ui/shell/player_keys.h"
#include "ui/shell/window_title.h"
#include "ui/small/slim_body.h"
#include "ui/small/small_body.h"
#include "ui/small/small_menu.h"
#include "ui/small/veil.h"

#include <QApplication>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QShortcut>
#include <QWindow>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::ui {

namespace {

constexpr auto kRestsAfter = 900ms;
/// Longer when it has only just opened or the keyboard is used.
constexpr auto kRestsLater = 4s;
/// From the edges of the screen, when it opens for the first time.
constexpr int kFromEdge = 24;

} // namespace

SmallPlayer::SmallPlayer(const Music& music, QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint)
    , m_music(music)
    , m_veil(new Veil(this))
{
    setObjectName(u"smallPlayer"_s);
    nameAfterSong(this, music.playback);
    setAccessibleName(tr("Small player"));
    setAttribute(Qt::WA_TranslucentBackground);
    applyOnTop();
    m_rest.setSingleShot(true);
    connect(&m_rest, &QTimer::timeout, this, &SmallPlayer::rest);
    connect(&music.settings, &core::Settings::smallPlayerChanged, this, &SmallPlayer::follow);
    // Something to tell, or nothing that plays: the controls are needed.
    const auto look = [this] {
        if (m_body != nullptr && !m_body->canRest()) {
            wake();
        } else if (!m_inside && !isResting() && !m_rest.isActive()) {
            m_rest.start(kRestsAfter);
        }
        fit();
    };
    connect(&music.playback.player(), &services::Player::stateChanged, this, look);
    connect(&music.playback.player(), &services::Player::songChanged, this, look);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, [this] {
        makeBody();
        fit();
    });
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::changed, this, [this] {
        m_backdrop.forget();
        update();
    });
    auto* quit = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q), this);
    connect(quit, &QShortcut::activated, qApp, &QCoreApplication::quit);
    makeBody();
    fit();
}

SmallPlayer::~SmallPlayer() = default;

void SmallPlayer::makeBody()
{
    for (QWidget* old : {static_cast<QWidget*>(m_body), static_cast<QWidget*>(m_slim)}) {
        if (old != nullptr) {
            old->hide();
            old->deleteLater();
        }
    }
    m_body = nullptr;
    m_slim = nullptr;
    QWidget* made = nullptr;
    if (m_music.settings.smallPlayer().slim) {
        m_slim = new SlimBody(m_music, this);
        m_slim->setEngineReady(m_engineReady);
        made = m_slim;
    } else {
        m_body = new SmallBody(m_music, this);
        m_body->setEngineReady(m_engineReady);
        connect(m_body, &SmallBody::fullWindowAsked, this, &SmallPlayer::fullWindowAsked);
        connect(m_body, &SmallBody::closeAsked, this, &QWidget::close);
        made = m_body;
    }
    made->show();
    m_veil->raise();
}

void SmallPlayer::follow()
{
    if (m_music.settings.smallPlayer().slim == (m_slim == nullptr)) {
        makeBody();
    } else if (m_body != nullptr) {
        m_body->follow();
    } else {
        m_slim->follow();
    }
    fit();
    applyOnTop();
    showClear();
    if (!m_music.settings.smallPlayer().rests || (m_body != nullptr && !m_body->canRest())) {
        wake();
    } else if (!m_inside) {
        m_rest.start(kRestsAfter);
    }
}

void SmallPlayer::applyOnTop()
{
    const bool onTop = canStayOnTop() && m_music.settings.smallPlayer().onTop;
    if (onTop == windowFlags().testFlag(Qt::WindowStaysOnTopHint)) {
        return;
    }
    // Changing it takes the window away for a moment.
    const bool shown = isVisible();
    const QPoint at = pos();
    setWindowFlag(Qt::WindowStaysOnTopHint, onTop);
    if (shown) {
        move(at);
        show();
    }
}

void SmallPlayer::fit()
{
    QWidget* body = m_body != nullptr ? static_cast<QWidget*>(m_body) : m_slim;
    const QSize wanted(body->minimumWidth(), body->layout()->totalSizeHint().height());
    body->setGeometry(QRect({}, wanted));
    if (wanted == size()) {
        return;
    }
    const QRect before = geometry();
    setFixedSize(wanted);
    const QScreen* on = screen();
    if (!m_placed || on == nullptr) {
        return;
    }
    const QRect room = on->availableGeometry();
    QRect after(before.topLeft(), wanted);
    if (before.center().y() > room.center().y()) {
        after.moveBottom(before.bottom());
    }
    after.moveLeft(
        std::clamp(after.left(), room.left(), std::max(room.left(), room.right() - after.width())));
    after.moveTop(std::clamp(after.top(), room.top(), std::max(room.top(), room.bottom() - after.height())));
    move(after.topLeft());
}

void SmallPlayer::placeFirst()
{
    const std::optional<QPoint> last = m_music.settings.smallPlace();
    const QScreen* on = last ? QGuiApplication::screenAt(*last + rect().center()) : nullptr;
    if (on != nullptr) {
        move(*last);
    } else if (const QScreen* here = screen()) {
        const int edge = tk::ui::scaled(kFromEdge);
        const QRect room = here->availableGeometry().adjusted(edge, edge, -edge, -edge);
        move(room.right() - width() + 1, room.bottom() - height() + 1);
    }
    m_placed = true;
}

void SmallPlayer::setCover(const QImage& cover)
{
    m_backdrop.setCover(cover);
    update();
}

void SmallPlayer::setEngineReady(bool ready)
{
    m_engineReady = ready;
    if (m_body != nullptr) {
        m_body->setEngineReady(ready);
    } else {
        m_slim->setEngineReady(ready);
    }
}

bool SmallPlayer::isResting() const
{
    return m_body != nullptr && m_body->isResting();
}

int SmallPlayer::clear() const
{
    return m_veil->clear();
}

void SmallPlayer::wake()
{
    m_rest.stop();
    if (m_body != nullptr) {
        m_body->setResting(false);
    }
}

void SmallPlayer::rest()
{
    if (m_inside || m_body == nullptr || !m_music.settings.smallPlayer().rests || !m_body->canRest()) {
        return;
    }
    if (QApplication::activePopupWidget() != nullptr) {
        m_rest.start(kRestsAfter);
        return;
    }
    // Hiding the part that has the keyboard would pass it on, as Tab does.
    setFocus();
    m_body->setResting(true);
}

void SmallPlayer::showClear()
{
    const QWidget* open = QApplication::activePopupWidget();
    const bool choosing = open != nullptr && open->objectName() == u"seeThrough"_s;
    m_veil->setClear(m_inside && !choosing ? 0 : m_music.settings.smallPlayer().clear);
}

void SmallPlayer::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    m_backdrop.paint(p, size());
}

void SmallPlayer::enterEvent(QEnterEvent* event)
{
    QWidget::enterEvent(event);
    m_inside = true;
    wake();
    showClear();
}

void SmallPlayer::leaveEvent(QEvent* event)
{
    QWidget::leaveEvent(event);
    m_inside = false;
    m_rest.start(kRestsAfter);
    showClear();
}

void SmallPlayer::showEvent(QShowEvent* event)
{
    if (!m_placed) {
        placeFirst();
    }
    QWidget::showEvent(event);
    m_rest.start(kRestsLater);
    showClear();
}

void SmallPlayer::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    m_music.settings.setSmallPlace(pos());
    m_inside = false;
    wake();
}

void SmallPlayer::closeEvent(QCloseEvent* event)
{
    QWidget::closeEvent(event);
    if (event->isAccepted()) {
        Q_EMIT closed();
    }
}

void SmallPlayer::mousePressEvent(QMouseEvent* event)
{
    // Wherever nothing else takes the press, it moves the window.
    if (event->button() == Qt::LeftButton && windowHandle() != nullptr) {
        windowHandle()->startSystemMove();
        return;
    }
    QWidget::mousePressEvent(event);
}

void SmallPlayer::keyPressEvent(QKeyEvent* event)
{
    if (pressPlayerKey(m_music, *event)) {
        return;
    }
    if (event->key() == Qt::Key_L && event->modifiers() == Qt::NoModifier && m_body != nullptr) {
        m_body->toggleLike();
        return;
    }
    QWidget::keyPressEvent(event);
}

bool SmallPlayer::focusNextPrevChild(bool next)
{
    wake();
    if (!m_inside) {
        m_rest.start(kRestsLater);
    }
    return QWidget::focusNextPrevChild(next);
}

} // namespace olivia::ui
