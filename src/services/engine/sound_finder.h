#pragma once

#include "services/engine/engine.h"
#include "services/player/sound_source.h"

#include <QHash>
#include <QPointer>
#include <QStringList>
#include <QTimer>

#include <chrono>
#include <optional>

class QProcess;

namespace olivia::services {

/// Finds where songs can be heard, with the playback engine, one song at a time. What the
/// listener waits for goes before what is prepared.
class SoundFinder : public SoundSource
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SoundFinder)

public:
    SoundFinder(Engine& engine, QString cacheFolder, QObject* parent = nullptr);
    ~SoundFinder() override;

    void find(const QString& songId) override;
    void stopFinding() override;
    void forget(const QString& songId) override;
    [[nodiscard]] std::optional<Sound> known(const QString& songId) const override;
    /// Songs that may be wanted soon, the likeliest first, in place of the ones named before.
    void prepare(const QStringList& songIds);
    /// A song to be kept: it is looked for when nothing else is.
    void prepareLast(const QString& songId);

    /// How much of the sound is fetched, in the engine's own words.
    void setFormat(const QString& format);
    /// An "http://" address the engine goes through; empty for the straight way.
    void setProxy(const QString& address);

    /// How long preparing rests after the first refusal; twice as long after each one more.
    static constexpr std::chrono::minutes kFirstRest{1};
    static constexpr std::chrono::minutes kLongestRest{60};
    [[nodiscard]] bool isResting() const { return m_rest.isActive(); }

private:
    void next();
    void run(const QString& songId);
    void stopRun();
    /// Stops what runs; what somebody else still waits for is looked for again later.
    void giveWay();
    void onEnded(bool ok);
    void onFailed(const QString& songId, SoundError error);
    [[nodiscard]] QStringList arguments(const QString& songId) const;

    Engine& m_engine;
    QString m_cacheFolder;
    QString m_format;
    QString m_proxy;
    QHash<QString, Sound> m_known;
    QString m_wanted;
    QStringList m_ahead;
    QString m_last;
    QString m_lastRunning;
    QString m_running;
    QPointer<QProcess> m_process;
    QTimer m_rest;
    std::chrono::minutes m_nextRest = kFirstRest;
};

/// The engine's answer for one song; nothing when it cannot be read.
[[nodiscard]] std::optional<Sound> soundFrom(const QString& songId, const QByteArray& answer);
/// What went wrong, from the engine's own words.
[[nodiscard]] SoundError soundErrorFrom(const QByteArray& words);

} // namespace olivia::services
