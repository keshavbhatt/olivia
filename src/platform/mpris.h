#pragma once

#include "platform/media_controls.h"

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QVariantMap>

namespace olivia::platform {

/// MPRIS2 (https://specifications.freedesktop.org/mpris-spec/latest/) on the session bus.
class Mpris : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Mpris)

public:
    /// Belongs to the controls.
    Mpris(MediaControls& controls, const QDBusConnection& bus);
    ~Mpris() override;

    [[nodiscard]] static QVariantMap metadataOf(const MediaState& state);
    [[nodiscard]] static QDBusObjectPath trackOf(const MediaState& state);

private:
    void registerService();
    void tellChanges();
    /// The properties that change while the app runs.
    [[nodiscard]] QVariantMap properties() const;

    MediaControls& m_controls;
    QDBusConnection m_bus;
    QObject* m_object;
    QString m_service;
    QVariantMap m_told;
};

class MprisRoot : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MprisRoot)
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes CONSTANT)
    Q_PROPERTY(bool CanRaise READ yes CONSTANT)
    Q_PROPERTY(bool HasTrackList READ no CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ schemes CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ types CONSTANT)

public:
    MprisRoot(MediaControls& controls, QObject* object);
    ~MprisRoot() override = default;

    [[nodiscard]] bool yes() const { return true; }
    [[nodiscard]] bool no() const { return false; }
    [[nodiscard]] QString identity() const;
    [[nodiscard]] QString desktopEntry() const;
    [[nodiscard]] QStringList schemes() const;
    [[nodiscard]] QStringList types() const;

public Q_SLOTS:
    // NOLINTBEGIN(readability-identifier-naming): the names are the protocol's.
    void Raise();
    void Quit();
    // NOLINTEND(readability-identifier-naming)

private:
    MediaControls& m_controls;
};

class MprisPlayer : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MprisPlayer)
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QString LoopStatus READ loop WRITE setLoop)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(bool Shuffle READ shuffled WRITE setShuffled)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ rate CONSTANT)
    Q_PROPERTY(double MaximumRate READ rate CONSTANT)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ hasSong)
    Q_PROPERTY(bool CanPause READ hasSong)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ yes CONSTANT)

public:
    MprisPlayer(MediaControls& controls, QObject* object);
    ~MprisPlayer() override = default;

    [[nodiscard]] bool yes() const { return true; }
    [[nodiscard]] QString status() const;
    [[nodiscard]] QString loop() const;
    void setLoop(const QString& loop);
    [[nodiscard]] double rate() const { return 1; }
    /// Songs play at their own pace, which the protocol allows.
    void setRate(double /*rate*/) {}
    [[nodiscard]] bool shuffled() const;
    void setShuffled(bool shuffled);
    [[nodiscard]] QVariantMap metadata() const;
    [[nodiscard]] double volume() const;
    void setVolume(double volume);
    [[nodiscard]] qlonglong position() const;
    [[nodiscard]] bool canGoNext() const;
    [[nodiscard]] bool canGoPrevious() const;
    [[nodiscard]] bool hasSong() const;
    [[nodiscard]] bool canSeek() const;

public Q_SLOTS:
    // NOLINTBEGIN(readability-identifier-naming): the names are the protocol's.
    void Next();
    void Previous();
    void Pause();
    void PlayPause();
    void Stop();
    void Play();
    void Seek(qlonglong by);
    void SetPosition(const QDBusObjectPath& track, qlonglong position);
    void OpenUri(const QString& uri);
    // NOLINTEND(readability-identifier-naming)

Q_SIGNALS:
    void Seeked(qlonglong position);

private:
    MediaControls& m_controls;
};

} // namespace olivia::platform
