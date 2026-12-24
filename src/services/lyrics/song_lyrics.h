#pragma once

#include "services/lyrics/lyrics_service.h"

#include <QHash>
#include <QObject>
#include <QSet>

namespace olivia::services {

class Store;

/// The words of the songs that were played, kept in the library so that they are there without the
/// internet too.
class SongLyrics : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SongLyrics)

public:
    enum class State
    {
        /// Not asked for yet.
        Unknown,
        Looking,
        Found,
        /// Nobody wrote them down, or the song has none.
        None,
        /// Not here, and nothing is asked of the internet.
        Offline,
        Failed,
    };

    SongLyrics(Store& store, LyricsService& service, QObject* parent = nullptr);
    ~SongLyrics() override;

    /// Looks for them when they are not here; changed() tells the rest.
    void look(const core::Song& song);
    [[nodiscard]] State state(const QString& song) const;
    /// Empty unless they were found.
    [[nodiscard]] const core::Lyrics& lyrics(const QString& song) const;
    /// The listener's own choice, which stays.
    void choose(const core::Song& song, const core::Lyrics& lyrics);
    [[nodiscard]] QFuture<LyricsAnswer> search(const QString& words);
    /// Asks for nothing while this is on.
    void setOffline(bool offline);

Q_SIGNALS:
    void changed(const QString& song);

private:
    struct Entry
    {
        State state = State::Unknown;
        core::Lyrics lyrics;
    };

    [[nodiscard]] bool read(const QString& song);
    void keep(const core::Song& song, const core::Lyrics& lyrics, bool chosen);
    void set(const QString& song, State state, const core::Lyrics& lyrics = {});
    void onAnswer(const core::Song& song, const LyricsAnswer& answer);

    Store& m_store;
    LyricsService& m_service;
    /// Of the songs that were looked at since the start.
    QHash<QString, Entry> m_entries;
    bool m_offline = false;
};

} // namespace olivia::services
