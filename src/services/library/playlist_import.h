#pragma once

#include "core/music/song.h"
#include "core/music/song_table.h"
#include "services/catalogue/catalogue.h"

#include <QObject>
#include <QUrl>

#include <optional>

namespace olivia::services {

/// The page of a YouTube or YouTube Music playlist behind a link; empty for any other link.
[[nodiscard]] QString playlistPageOf(const QString& link);

/// The song that was found for a name, or none that is the same song.
[[nodiscard]] std::optional<core::Song> bestFor(const core::NamedSong& wanted,
                                                const QList<core::Song>& found);

/// Reads one playlist from elsewhere: all of a page of the catalogue, or songs by their names,
/// which are looked up one after another.
class PlaylistImport : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaylistImport)

public:
    explicit PlaylistImport(Catalogue& catalogue, QObject* parent = nullptr);
    ~PlaylistImport() override;

    /// Either ends what was going on before.
    void readPage(const QString& pageId);
    void lookUp(const QList<core::NamedSong>& songs);
    void stop();

    [[nodiscard]] QString name() const { return m_name; }
    /// The ones found, in their order.
    [[nodiscard]] QList<core::Song> songs() const;
    [[nodiscard]] const QList<core::NamedSong>& missing() const { return m_missing; }
    [[nodiscard]] qsizetype done() const { return m_done; }
    [[nodiscard]] qsizetype total() const { return m_wanted.size(); }
    [[nodiscard]] CatalogueError error() const { return m_error; }

Q_SIGNALS:
    void moved();
    /// Everything there is has been read, or `error` says why not.
    void finished();

private:
    void takePage(const PageAnswer& answer);
    void lookUpNext();
    void take(qsizetype index, const SongPage& page);
    void end(CatalogueError error);

    Catalogue& m_catalogue;
    /// Answers to an earlier job are not taken.
    int m_job = 0;
    QString m_name;
    QList<core::NamedSong> m_wanted;
    QList<core::Song> m_found;
    QList<core::NamedSong> m_missing;
    qsizetype m_next = 0;
    qsizetype m_done = 0;
    CatalogueError m_error = CatalogueError::None;
};

} // namespace olivia::services
