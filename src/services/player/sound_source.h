#pragma once

#include <QDateTime>
#include <QObject>
#include <QUrl>

#include <optional>

namespace olivia::services {

/// Where a song can be heard, for a few hours.
struct Sound
{
    QString songId{};
    QUrl url{};
    QString userAgent{};
    /// The address refuses until then.
    QDateTime readyAt{};
    QDateTime endsAt{};
};

enum class SoundError
{
    Offline,
    /// The service will not serve us now.
    Refused,
    /// The song cannot be heard: taken down, or not in this country.
    Unavailable,
    /// Its file is gone, or on a drive that is not connected.
    NotThere,
    /// The playback engine is missing or does not run.
    Engine,
    Unknown,
};

/// Tells the player where a song can be heard.
class SoundSource : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SoundSource)

public:
    explicit SoundSource(QObject* parent = nullptr);
    ~SoundSource() override;

    /// The listener waits for this song: found() or failed() follows, at once when it is known.
    virtual void find(const QString& songId) = 0;
    /// Nobody waits any more.
    virtual void stopFinding() = 0;
    /// The address stopped working before its time.
    virtual void forget(const QString& songId) = 0;
    /// What is known without looking.
    [[nodiscard]] virtual std::optional<Sound> known(const QString& songId) const = 0;

Q_SIGNALS:
    void found(const olivia::services::Sound& sound);
    void failed(const QString& songId, olivia::services::SoundError error);
    /// A song nobody waits for is known now.
    void prepared(const QString& songId);
    /// Nor can it be known now.
    void notPrepared(const QString& songId, olivia::services::SoundError error);
};

} // namespace olivia::services
