#include "app/desktop.h"

#include "core/settings/settings.h"
#include "services/covers/covers.h"
#include "services/library/library.h"
#include "services/playback/playback.h"
#include "ui/shell/main_window.h"
#include "ui/shell/tray.h"
#include "ui/small/small_player.h"

#include <QApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QImage>
#include <QTimer>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::app {

using platform::MediaControls;
using platform::MediaState;
using services::Player;
using std::chrono::duration_cast;
using std::chrono::microseconds;
using std::chrono::milliseconds;

namespace {

constexpr int kPictureSide = 512;
constexpr double kFullVolume = 100;
/// A song that moved this much more or less than the time that went by has jumped.
constexpr auto kJump = 1200ms;
/// A message waits this long for the cover, and for a listener who skips on.
constexpr auto kTellAfter = 900ms;
/// One of Olivia's windows has the keyboard.
bool isInFront()
{
    const QWidget* window = QApplication::activeWindow();
    return window != nullptr && window->isVisible() && !window->isMinimized();
}

const QString kLike = u"like"_s;
const QString kSkip = u"skip"_s;
/// Some panels take the keyboard as they are clicked, so the window has only just lost it.
constexpr auto kJustLeft = 500ms;

} // namespace

Desktop::Desktop(const ui::Music& music, ui::MainWindow& window, QString folder, QObject* parent)
    : QObject(parent)
    , m_music(music)
    , m_window(window)
    , m_folder(std::move(folder))
    , m_telling(new QTimer(this))
{
    // A picture of an earlier run; its folder holds nothing else.
    QDir(m_folder).removeRecursively();
    QGuiApplication::setQuitOnLastWindowClosed(false);
    window.installEventFilter(this);
    QCoreApplication::instance()->installEventFilter(this);
    if (ui::Tray::isThere()) {
        m_tray = std::make_unique<ui::Tray>(music);
        connect(m_tray.get(), &ui::Tray::clicked, this, &Desktop::toggleWindow);
        connect(m_tray.get(), &ui::Tray::openAsked, &window, &ui::MainWindow::bringForward);
        connect(m_tray.get(), &ui::Tray::hideAsked, this, &Desktop::hideWindow);
        m_tray->setWindowShown(window.isVisible());
        connect(m_tray.get(), &ui::Tray::smallPlayerAsked, &window, &ui::MainWindow::openSmallPlayer);
    }
    window.setTrayThere(m_tray != nullptr);

    m_telling->setSingleShot(true);
    m_telling->setInterval(kTellAfter);
    connect(m_telling, &QTimer::timeout, this, &Desktop::tell);
    connect(&m_notifier, &platform::Notifier::chosen, this, &Desktop::onButton);
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            m_notifier.clear();
        }
    });

    const Player& player = music.playback.player();
    connect(&player, &Player::songChanged, this, &Desktop::onSong);
    connect(&player, &Player::stateChanged, this, &Desktop::showState);
    connect(&player, &Player::lengthChanged, this, &Desktop::showState);
    connect(&player, &Player::volumeChanged, this, &Desktop::showState);
    connect(&music.playback, &services::Playback::queueChanged, this, &Desktop::showState);
    connect(&player, &Player::positionChanged, this, &Desktop::onPosition);
    connectControls();
    onSong();
}

Desktop::~Desktop() = default;

void Desktop::connectControls()
{
    services::Playback& playback = m_music.playback;
    Player& player = playback.player();
    m_controls.setPosition([&player] { return duration_cast<microseconds>(player.position()); });
    connect(&m_controls, &MediaControls::playAsked, &player, &Player::resume);
    connect(&m_controls, &MediaControls::pauseAsked, &player, &Player::pause);
    connect(&m_controls, &MediaControls::stopAsked, &player, &Player::pause);
    connect(&m_controls, &MediaControls::toggleAsked, &player, &Player::toggle);
    connect(&m_controls, &MediaControls::nextAsked, &playback, &services::Playback::next);
    connect(&m_controls, &MediaControls::previousAsked, &playback, &services::Playback::previous);
    connect(&m_controls, &MediaControls::seekAsked, &player,
            [&player](microseconds position) { player.seek(duration_cast<milliseconds>(position)); });
    connect(&m_controls, &MediaControls::volumeAsked, &player, [this, &player](double volume) {
        player.setVolume(qRound(volume * kFullVolume));
        m_music.settings.setVolume(player.volume());
    });
    connect(&m_controls, &MediaControls::shuffleAsked, &playback, &services::Playback::setShuffled);
    connect(&m_controls, &MediaControls::repeatAsked, &playback, &services::Playback::setRepeating);
    connect(&m_controls, &MediaControls::openAsked, this, &Desktop::openAsked);
    connect(&m_controls, &MediaControls::raiseAsked, &m_window, &ui::MainWindow::bringForward);
    connect(&m_controls, &MediaControls::quitAsked, qApp, &QCoreApplication::quit);
}

void Desktop::onSong()
{
    const core::Song song = m_music.playback.player().song();
    if (song.id == m_song) {
        showState();
        return;
    }
    m_song = song.id;
    ++m_track;
    if (!m_picture.isEmpty()) {
        QFile::remove(std::exchange(m_picture, {}));
    }
    showState();
    if (song.id.isEmpty()) {
        return;
    }
    // Another name for every song: desktops keep the picture they know by its name.
    m_music.covers.ask(song.cover, kPictureSide, this, [this, track = m_track](const QImage& cover) {
        const QString file = m_folder + u'/' + QString::number(track) + u".png"_s;
        if (track == m_track && !cover.isNull() && QDir().mkpath(m_folder) && cover.save(file)) {
            m_picture = file;
            showState();
        }
    });
}

void Desktop::onPosition()
{
    const Player& player = m_music.playback.player();
    const milliseconds now = player.position();
    const bool plays = player.state() == Player::State::Playing;
    const milliseconds expected = m_at + (plays && m_since.isValid() ? milliseconds(m_since.elapsed()) : 0ms);
    m_at = now;
    m_since.start();
    if (std::chrono::abs(now - expected) > kJump) {
        Q_EMIT m_controls.jumped(duration_cast<microseconds>(now));
    }
}

void Desktop::showState()
{
    const services::Playback& playback = m_music.playback;
    const Player& player = playback.player();
    const core::Song& song = player.song();
    const bool some = !song.id.isEmpty();
    QStringList artists;
    for (const core::Credit& artist : song.artists) {
        artists.append(artist.name);
    }
    using Status = MediaState::Status;
    const bool online = core::isOnline(song.id);
    if (player.isLive()) {
        artists.append(tr("Live radio"));
    }
    m_controls.setState({.status = !some              ? Status::Stopped
                                   : player.isGoing() ? Status::Playing
                                                      : Status::Paused,
                         .track = m_track,
                         .title = song.title,
                         .artists = artists,
                         .album = song.album.name,
                         .picture = m_picture.isEmpty() ? QUrl() : QUrl::fromLocalFile(m_picture),
                         .page = online ? QUrl(u"https://music.youtube.com/watch?v="_s + song.id) : QUrl(),
                         .length = duration_cast<microseconds>(player.length()),
                         .volume = player.isMuted() ? 0 : player.volume() / kFullVolume,
                         .canGoNext = !playback.queue().coming().isEmpty(),
                         .canGoPrevious = some && !player.isLive(),
                         .canSeek = some && player.length() > 0ms,
                         .shuffled = playback.queue().isShuffled(),
                         .repeats = playback.isRepeating()});
    if (player.state() == Player::State::Playing && song.id != m_told) {
        m_told = song.id;
        m_telling->start();
    }
}

void Desktop::tell()
{
    const Player& player = m_music.playback.player();
    const core::Song& song = player.song();
    if (!m_music.settings.tellsSongs() || !player.isGoing() || song.id != m_told || isInFront()) {
        return;
    }
    m_shown = song;
    const bool liked = m_music.library.isLiked(song.id);
    QList<std::pair<QString, QString>> buttons{{kLike, liked ? tr("Unlike") : tr("Like")}};
    if (!player.isLive()) {
        buttons.append({kSkip, tr("Skip")});
    }
    m_notifier.show({.title = song.title,
                     .text = player.isLive() ? tr("Live radio") : song.artistNames(),
                     .picture = m_picture,
                     .buttons = buttons});
}

void Desktop::onButton(const QString& button)
{
    // The next song may have begun since the message came.
    if (button == kLike) {
        m_music.library.setLiked(m_shown, !m_music.library.isLiked(m_shown.id));
    } else if (button == kSkip) {
        if (m_music.playback.player().song().id == m_shown.id) {
            m_music.playback.next();
        }
    } else {
        m_window.bringForward();
    }
}

bool Desktop::staysWithout() const
{
    // Without a place by the clock only the music shows that Olivia is still there.
    return !m_quits && m_music.settings.keepsPlaying() &&
           (m_tray != nullptr || m_music.playback.player().isGoing());
}

void Desktop::leaveWindow()
{
    m_window.hide();
    if (!m_music.settings.toldOfTray()) {
        m_music.settings.setToldOfTray();
        const bool plays = m_music.playback.player().isGoing();
        m_notifier.show(
            {.title = plays ? tr("Olivia is still playing") : tr("Olivia is still here"),
             .text = m_tray != nullptr
                         ? tr("Open it again from the tray or the app menu. Settings, Desktop changes this.")
                         : tr("Open it again from the app menu. Settings, Desktop changes this.")});
    }
}

void Desktop::toggleWindow()
{
    const auto inFront = [this](const QWidget& window) {
        return !window.isMinimized() &&
               (window.isActiveWindow() || (m_left.isValid() && m_left.durationElapsed() < kJustLeft));
    };
    ui::SmallPlayer* small = m_window.smallPlayer();
    if (small != nullptr && small->isVisible()) {
        if (inFront(*small)) {
            hideWindow();
        } else {
            small->raise();
            small->activateWindow();
        }
    } else if (m_window.isVisible() && inFront(m_window)) {
        hideWindow();
    } else if (m_hidSmall) {
        m_window.openSmallPlayer();
    } else {
        m_window.bringForward();
    }
}

void Desktop::hideWindow()
{
    ui::SmallPlayer* small = m_window.smallPlayer();
    m_hidSmall = small != nullptr && small->isVisible();
    if (m_hidSmall) {
        small->hide();
        return;
    }
    m_window.setFullScreen(false);
    m_window.hide();
}

void Desktop::followWindow(const QWidget& window, QEvent::Type event)
{
    if (event == QEvent::WindowDeactivate) {
        m_left.start();
    } else if (event == QEvent::Show || event == QEvent::Hide) {
        const bool shown = event == QEvent::Show;
        if (shown) {
            m_hidSmall = false;
        }
        const QWidget* small = m_window.smallPlayer();
        const QWidget* other = &window == &m_window ? small : &m_window;
        if (m_tray != nullptr) {
            m_tray->setWindowShown(shown || (other != nullptr && other->isVisible()));
        }
    }
}

bool Desktop::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == &m_window || (watched == m_window.smallPlayer() && watched != nullptr)) {
        followWindow(*static_cast<QWidget*>(watched), event->type());
    }
    if (event->type() == QEvent::Quit) {
        m_quits = true;
    } else if (event->type() == QEvent::Close && watched == &m_window && !m_quits) {
        if (staysWithout()) {
            event->ignore();
            leaveWindow();
            return true;
        }
        m_quits = true;
        QMetaObject::invokeMethod(qApp, &QCoreApplication::quit, Qt::QueuedConnection);
    }
    return QObject::eventFilter(watched, event);
}

} // namespace olivia::app
