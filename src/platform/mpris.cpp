#include "platform/mpris.h"

#include "platform/logging.h"

#include <QCoreApplication>
#include <QDBusError>
#include <QDBusMessage>
#include <QGuiApplication>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace olivia::platform {

using Status = MediaState::Status;
using std::chrono::microseconds;

namespace {

const QString kPath = u"/org/mpris/MediaPlayer2"_s;
const QString kPlayer = u"org.mpris.MediaPlayer2.Player"_s;

QString nameOf(Status status)
{
    switch (status) {
    case Status::Playing:
        return u"Playing"_s;
    case Status::Paused:
        return u"Paused"_s;
    case Status::Stopped:
        break;
    }
    return u"Stopped"_s;
}

QString loopOf(const MediaState& state)
{
    return state.repeats ? u"Track"_s : u"None"_s;
}

} // namespace

Mpris::Mpris(MediaControls& controls, const QDBusConnection& bus)
    : QObject(&controls)
    , m_controls(controls)
    , m_bus(bus)
    , m_object(new QObject(this))
{
    new MprisRoot(controls, m_object);
    new MprisPlayer(controls, m_object);
    registerService();
    m_told = properties();
    connect(&controls, &MediaControls::changed, this, &Mpris::tellChanges);
}

Mpris::~Mpris()
{
    if (!m_service.isEmpty()) {
        m_bus.unregisterObject(kPath);
        m_bus.unregisterService(m_service);
    }
}

void Mpris::registerService()
{
    if (!m_bus.isConnected() || !m_bus.registerObject(kPath, m_object, QDBusConnection::ExportAdaptors)) {
        qCInfo(lcPlatform) << "no media controls:" << m_bus.lastError().message();
        return;
    }
    // Another profile that runs has the plain name; the protocol has a form for a second one.
    // A flatpak may only have the name it is known by.
    const QString flatpak = qEnvironmentVariable("FLATPAK_ID");
    const QString plain = u"org.mpris.MediaPlayer2."_s + (flatpak.isEmpty() ? u"olivia"_s : flatpak);
    const QString own = plain + u".instance"_s + QString::number(QCoreApplication::applicationPid());
    for (const QString& name : {plain, own}) {
        if (m_bus.registerService(name)) {
            m_service = name;
            return;
        }
    }
    qCInfo(lcPlatform) << "no media controls:" << m_bus.lastError().message();
    m_bus.unregisterObject(kPath);
}

QDBusObjectPath Mpris::trackOf(const MediaState& state)
{
    return QDBusObjectPath(state.title.isEmpty()
                               ? u"/org/mpris/MediaPlayer2/TrackList/NoTrack"_s
                               : QString(u"/com/ktechpit/olivia/track/"_s + QString::number(state.track)));
}

QVariantMap Mpris::metadataOf(const MediaState& state)
{
    QVariantMap map{{u"mpris:trackid"_s, QVariant::fromValue(trackOf(state))}};
    if (state.title.isEmpty()) {
        return map;
    }
    map.insert(u"xesam:title"_s, state.title);
    if (!state.artists.isEmpty()) {
        map.insert(u"xesam:artist"_s, state.artists);
    }
    if (!state.album.isEmpty()) {
        map.insert(u"xesam:album"_s, state.album);
    }
    if (state.length > microseconds(0)) {
        map.insert(u"mpris:length"_s, static_cast<qlonglong>(state.length.count()));
    }
    if (!state.picture.isEmpty()) {
        map.insert(u"mpris:artUrl"_s, state.picture.toString(QUrl::FullyEncoded));
    }
    if (!state.page.isEmpty()) {
        map.insert(u"xesam:url"_s, state.page.toString(QUrl::FullyEncoded));
    }
    return map;
}

QVariantMap Mpris::properties() const
{
    const MediaState& state = m_controls.state();
    const bool some = !state.title.isEmpty();
    return {{u"PlaybackStatus"_s, nameOf(state.status)},
            {u"LoopStatus"_s, loopOf(state)},
            {u"Shuffle"_s, state.shuffled},
            {u"Metadata"_s, metadataOf(state)},
            {u"Volume"_s, state.volume},
            {u"CanGoNext"_s, state.canGoNext},
            {u"CanGoPrevious"_s, state.canGoPrevious},
            {u"CanPlay"_s, some},
            {u"CanPause"_s, some},
            {u"CanSeek"_s, state.canSeek}};
}

void Mpris::tellChanges()
{
    const QVariantMap now = properties();
    QVariantMap changed;
    for (auto it = now.cbegin(); it != now.cend(); ++it) {
        if (m_told.value(it.key()) != it.value()) {
            changed.insert(it.key(), it.value());
        }
    }
    m_told = now;
    if (changed.isEmpty() || m_service.isEmpty()) {
        return;
    }
    QDBusMessage message =
        QDBusMessage::createSignal(kPath, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
    message << kPlayer << changed << QStringList();
    m_bus.send(message);
}

MprisRoot::MprisRoot(MediaControls& controls, QObject* object)
    : QDBusAbstractAdaptor(object)
    , m_controls(controls)
{}

QString MprisRoot::identity() const
{
    return QGuiApplication::applicationDisplayName();
}

QString MprisRoot::desktopEntry() const
{
    return QGuiApplication::desktopFileName();
}

QStringList MprisRoot::schemes() const
{
    return {u"file"_s, u"https"_s};
}

QStringList MprisRoot::types() const
{
    return {u"audio/mpeg"_s,       u"audio/flac"_s, u"audio/ogg"_s,
            u"audio/x-opus+ogg"_s, u"audio/mp4"_s,  u"audio/x-wav"_s};
}

void MprisRoot::Raise()
{
    Q_EMIT m_controls.raiseAsked();
}

void MprisRoot::Quit()
{
    Q_EMIT m_controls.quitAsked();
}

MprisPlayer::MprisPlayer(MediaControls& controls, QObject* object)
    : QDBusAbstractAdaptor(object)
    , m_controls(controls)
{
    connect(&controls, &MediaControls::jumped, this,
            [this](microseconds position) { Q_EMIT Seeked(position.count()); });
}

QString MprisPlayer::status() const
{
    return nameOf(m_controls.state().status);
}

QString MprisPlayer::loop() const
{
    return loopOf(m_controls.state());
}

void MprisPlayer::setLoop(const QString& loop)
{
    Q_EMIT m_controls.repeatAsked(loop == "Track"_L1);
}

bool MprisPlayer::shuffled() const
{
    return m_controls.state().shuffled;
}

void MprisPlayer::setShuffled(bool shuffled)
{
    Q_EMIT m_controls.shuffleAsked(shuffled);
}

QVariantMap MprisPlayer::metadata() const
{
    return Mpris::metadataOf(m_controls.state());
}

double MprisPlayer::volume() const
{
    return m_controls.state().volume;
}

void MprisPlayer::setVolume(double volume)
{
    if (std::isfinite(volume)) {
        Q_EMIT m_controls.volumeAsked(std::clamp(volume, 0.0, 1.0));
    }
}

qlonglong MprisPlayer::position() const
{
    return m_controls.position().count();
}

bool MprisPlayer::canGoNext() const
{
    return m_controls.state().canGoNext;
}

bool MprisPlayer::canGoPrevious() const
{
    return m_controls.state().canGoPrevious;
}

bool MprisPlayer::hasSong() const
{
    return !m_controls.state().title.isEmpty();
}

bool MprisPlayer::canSeek() const
{
    return m_controls.state().canSeek;
}

void MprisPlayer::Next()
{
    if (canGoNext()) {
        Q_EMIT m_controls.nextAsked();
    }
}

void MprisPlayer::Previous()
{
    if (canGoPrevious()) {
        Q_EMIT m_controls.previousAsked();
    }
}

void MprisPlayer::Pause()
{
    Q_EMIT m_controls.pauseAsked();
}

void MprisPlayer::PlayPause()
{
    Q_EMIT m_controls.toggleAsked();
}

void MprisPlayer::Stop()
{
    Q_EMIT m_controls.stopAsked();
}

void MprisPlayer::Play()
{
    Q_EMIT m_controls.playAsked();
}

void MprisPlayer::Seek(qlonglong by)
{
    if (!canSeek()) {
        return;
    }
    const microseconds to = std::max(microseconds(0), m_controls.position() + microseconds(by));
    // The protocol: past the end means the next song.
    if (m_controls.state().length > microseconds(0) && to >= m_controls.state().length) {
        Next();
    } else {
        Q_EMIT m_controls.seekAsked(to);
    }
}

void MprisPlayer::SetPosition(const QDBusObjectPath& track, qlonglong position)
{
    // Meant for a song that is over: too late.
    if (canSeek() && track == Mpris::trackOf(m_controls.state()) && position >= 0 &&
        microseconds(position) <= m_controls.state().length) {
        Q_EMIT m_controls.seekAsked(microseconds(position));
    }
}

void MprisPlayer::OpenUri(const QString& uri)
{
    Q_EMIT m_controls.openAsked(uri);
}

} // namespace olivia::platform
