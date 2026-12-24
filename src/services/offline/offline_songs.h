#pragma once

#include "core/music/song.h"
#include "services/player/sound_source.h"

#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#include <chrono>
#include <functional>
#include <memory>

class QNetworkReply;

namespace olivia::services {

class Store;

/// Songs kept on this computer to be heard here without the internet. They are fetched one
/// after another, in the background, and go on where they were at the next start.
class OfflineSongs : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(OfflineSongs)

public:
    enum class State
    {
        None,
        Waiting,
        Kept,
        Failed,
    };
    /// What stops the fetching of all of them.
    enum class Problem
    {
        None,
        Offline,
        DiskFull,
    };
    /// Those that were asked for together, such as an album.
    struct Batch
    {
        QString name{};
        qsizetype kept = 0;
        qsizetype total = 0;
    };

    /// `prepare` finds where one song can be heard: `sounds` says when it is known.
    OfflineSongs(Store& store, SoundSource& sounds, std::function<void(const QString&)> prepare,
                 QString folder, QObject* parent = nullptr);
    ~OfflineSongs() override;

    /// `name` says what they are: "Low Tide Letters". Files of the listener's own are left out.
    void keep(const QList<core::Song>& songs, const QString& name);
    /// Takes them, and what was fetched of them, off this computer.
    void remove(const QStringList& songIds);
    void removeAll();
    /// Gives up those of the batch that are not there yet.
    void stop(const QString& name);
    /// Tries again: one that failed, or whatever a problem stopped.
    void retry(const QString& songId);
    void retry();
    /// Nothing is fetched while it is held.
    void setHeld(bool held);

    /// The latest first; those not fetched yet, which wait in the order they were asked for, before them.
    [[nodiscard]] QList<core::Song> songs() const;
    [[nodiscard]] QList<core::Song> keptSongs() const;
    /// Kept songs with these words in their title, artists or album.
    [[nodiscard]] QList<core::Song> find(const QString& words) const;
    [[nodiscard]] State state(const QString& songId) const { return m_songs.value(songId).state; }
    [[nodiscard]] bool isKept(const QString& songId) const { return state(songId) == State::Kept; }
    /// What it was kept as.
    [[nodiscard]] QString nameOf(const QString& songId) const { return m_songs.value(songId).name; }
    [[nodiscard]] QString pathOf(const QString& songId) const;
    [[nodiscard]] qsizetype keptCount() const;
    [[nodiscard]] qint64 bytes() const;

    /// The song on its way, empty when none is, and how much of it is here.
    [[nodiscard]] QString current() const { return m_current; }
    [[nodiscard]] int percent() const { return m_percent; }
    /// What is being fetched; without a name when nothing is.
    [[nodiscard]] Batch batch() const;
    [[nodiscard]] qsizetype waiting() const;
    [[nodiscard]] Problem problem() const { return m_problem; }

    static constexpr std::chrono::minutes kFirstRest{1};
    static constexpr std::chrono::minutes kLongestRest{60};

Q_SIGNALS:
    /// Which songs are kept or wanted, or how one of them stands.
    void changed();
    void moved();
    void kept(const olivia::core::Song& song);

private:
    struct Entry
    {
        State state = State::None;
        QString name;
        qint64 place = 0;
        qint64 bytes = 0;
    };

    void load();
    void next();
    void fetch(const Sound& sound);
    void askPart();
    void onData();
    void onPart();
    void finish();
    void fail(SoundError error);
    void rest(Problem problem);
    void drop();
    void write(const QString& songId, const Entry& entry);
    [[nodiscard]] QString fileOf(const QString& songId, bool whole = true) const;
    [[nodiscard]] QString firstWaiting() const;
    [[nodiscard]] std::optional<core::Song> songOf(const QString& songId) const;

    Store& m_store;
    SoundSource& m_sounds;
    std::function<void(const QString&)> m_prepare;
    QString m_folder;
    QNetworkAccessManager m_network;
    QHash<QString, Entry> m_songs;
    qint64 m_lastPlace = 0;

    QString m_current;
    Sound m_sound;
    QPointer<QNetworkReply> m_reply;
    std::unique_ptr<QFile> m_file;
    qint64 m_size = 0;
    int m_percent = 0;
    int m_tries = 0;
    Problem m_problem = Problem::None;
    bool m_held = false;
    QTimer m_again;
    std::chrono::minutes m_rest = kFirstRest;
};

} // namespace olivia::services
