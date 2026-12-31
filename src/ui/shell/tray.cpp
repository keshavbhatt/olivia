#include "ui/shell/tray.h"

#include "services/library/library.h"
#include "services/playback/playback.h"
#include "tk/ui/icons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QSystemTrayIcon>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Player;

namespace {

constexpr int kMostWords = 260;

QIcon mark()
{
    return tk::ui::icons::themed(u"headphones"_s, tk::ui::Tone::Accent);
}

} // namespace

Tray::Tray(const Music& music, QObject* parent)
    : QObject(parent)
    , m_music(music)
    , m_icon(new QSystemTrayIcon(mark(), this))
{
    m_menu.setObjectName(u"trayMenu"_s);
    fill();
    m_icon->setContextMenu(&m_menu);
    connect(m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger) {
            Q_EMIT clicked();
        } else if (reason == QSystemTrayIcon::MiddleClick) {
            m_music.playback.player().toggle();
        }
    });
    const Player& player = music.playback.player();
    connect(&player, &Player::stateChanged, this, &Tray::refresh);
    connect(&player, &Player::songChanged, this, &Tray::refresh);
    connect(&music.playback, &services::Playback::queueChanged, this, &Tray::refresh);
    connect(&music.library, &services::Library::likedChanged, this, &Tray::refresh);
    // The desktop keeps the picture it was given.
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::changed, this, [this] { m_icon->setIcon(mark()); });
    refresh();
    m_icon->show();
}

Tray::~Tray() = default;

bool Tray::isThere()
{
    return QSystemTrayIcon::isSystemTrayAvailable();
}

void Tray::fill()
{
    using tk::ui::addMenuItem;
    services::Playback& playback = m_music.playback;
    m_song = addMenuItem(&m_menu, u"music"_s, QString());
    connect(m_song, &QAction::triggered, this, &Tray::openAsked);
    m_menu.addSeparator();
    m_play = addMenuItem(&m_menu, u"play"_s, tr("Play"));
    connect(m_play, &QAction::triggered, &playback.player(), &Player::toggle);
    m_next = addMenuItem(&m_menu, u"skip-forward"_s, tr("Next"));
    connect(m_next, &QAction::triggered, &playback, &services::Playback::next);
    m_previous = addMenuItem(&m_menu, u"skip-back"_s, tr("Previous"));
    connect(m_previous, &QAction::triggered, &playback, &services::Playback::previous);
    m_like = addMenuItem(&m_menu, u"heart"_s, tr("Like"));
    connect(m_like, &QAction::triggered, this, [this] {
        const core::Song& song = m_music.playback.player().song();
        m_music.library.setLiked(song, !m_music.library.isLiked(song.id));
    });
    m_menu.addSeparator();
    connect(addMenuItem(&m_menu, u"picture-in-picture-2"_s, tr("Small player")), &QAction::triggered, this,
            &Tray::smallPlayerAsked);
    connect(addMenuItem(&m_menu, u"app-window"_s, tr("Open Olivia")), &QAction::triggered, this,
            &Tray::openAsked);
    m_hide = addMenuItem(&m_menu, u"eye-off"_s, tr("Hide the window"));
    connect(m_hide, &QAction::triggered, this, &Tray::hideAsked);
    connect(addMenuItem(&m_menu, u"power"_s, tr("Quit")), &QAction::triggered, qApp, &QCoreApplication::quit);
}

void Tray::setWindowShown(bool shown)
{
    m_hide->setVisible(shown);
}

void Tray::refresh()
{
    const services::Playback& playback = m_music.playback;
    const Player& player = playback.player();
    const core::Song& song = player.song();
    const bool some = !song.id.isEmpty();
    const QFontMetrics words(m_menu.font());
    m_song->setText(tk::ui::buttonText(words.elidedText(some ? song.title : tr("Nothing is playing"),
                                                        Qt::ElideRight, tk::ui::scaled(kMostWords))));
    m_song->setEnabled(some);
    m_play->setText(!player.isGoing() ? tr("Play") : player.isLive() ? tr("Stop") : tr("Pause"));
    m_play->setIcon(tk::ui::icons::themed(!player.isGoing() ? u"play"_s
                                          : player.isLive() ? u"square"_s
                                                            : u"pause"_s));
    m_like->setText(m_music.library.isLiked(song.id) ? tr("Unlike") : tr("Like"));
    m_next->setEnabled(!playback.queue().coming().isEmpty());
    for (QAction* item : {m_play, m_previous, m_like}) {
        item->setEnabled(some);
    }
    m_previous->setEnabled(some && !player.isLive());
    QStringList parts{some ? song.title : QGuiApplication::applicationDisplayName(), song.artistNames()};
    parts.removeAll(QString());
    m_icon->setToolTip(tk::ui::plainTip(parts.join(u" - "_s)));
}

} // namespace olivia::ui
