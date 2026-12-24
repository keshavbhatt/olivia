#include "services/library/playlist_import.h"

#include "services/catalogue/match.h"

#include <QRegularExpression>
#include <QSet>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::services {

using core::NamedSong;
using core::Song;

namespace {

constexpr qsizetype kMostSongs = 5000;
/// Songs looked up at the same time.
constexpr int kTogether = 3;

} // namespace

QString playlistPageOf(const QString& link)
{
    QString text = link.trimmed();
    if (!text.contains(u"://"_s)) {
        text.prepend(u"https://"_s);
    }
    const QUrl url(text);
    const QString host = url.host().toLower();
    static const QStringList kHosts{u"youtube.com"_s, u"www.youtube.com"_s, u"m.youtube.com"_s,
                                    u"music.youtube.com"_s, u"youtu.be"_s};
    static const QRegularExpression kList(uR"(^[A-Za-z0-9_-]{2,80}$)"_s);
    const QString list = QUrlQuery(url).queryItemValue(u"list"_s);
    // A radio ("RD...") is made anew for everyone, and the listener's own lists need their account.
    const bool isShared = !list.startsWith(u"RD"_s) && list != u"LL"_s && list != u"WL"_s && list != u"LM"_s;
    return kHosts.contains(host) && isShared && kList.match(list).hasMatch() ? QString(u"VL"_s + list)
                                                                             : QString();
}

PlaylistImport::PlaylistImport(Catalogue& catalogue, QObject* parent)
    : QObject(parent)
    , m_catalogue(catalogue)
{}

PlaylistImport::~PlaylistImport() = default;

void PlaylistImport::stop()
{
    ++m_job;
    m_name.clear();
    m_wanted.clear();
    m_found.clear();
    m_missing.clear();
    m_next = 0;
    m_done = 0;
    m_error = CatalogueError::None;
}

QList<Song> PlaylistImport::songs() const
{
    QList<Song> songs;
    QSet<QString> seen;
    for (const Song& song : m_found) {
        if (!song.id.isEmpty() && !seen.contains(song.id)) {
            seen.insert(song.id);
            songs.append(song);
        }
    }
    return songs;
}

void PlaylistImport::end(CatalogueError error)
{
    m_error = error;
    ++m_job;
    Q_EMIT finished();
}

void PlaylistImport::readPage(const QString& pageId)
{
    stop();
    m_catalogue.open(pageId).then(this, [this, job = m_job](const PageAnswer& answer) {
        if (job == m_job) {
            m_name = answer.page.about.title;
            takePage(answer);
        }
    });
}

void PlaylistImport::takePage(const PageAnswer& answer)
{
    const QList<Song> songs = answer.page.songs();
    m_found += songs;
    // What was read stays when a later part cannot be.
    if (answer.error != CatalogueError::None && m_found.isEmpty()) {
        end(answer.error);
        return;
    }
    if (songs.isEmpty() || answer.page.next.isEmpty() || m_found.size() >= kMostSongs) {
        end(m_found.isEmpty() ? CatalogueError::Changed : CatalogueError::None);
        return;
    }
    Q_EMIT moved();
    m_catalogue.morePage(answer.page.next).then(this, [this, job = m_job](const PageAnswer& more) {
        if (job == m_job) {
            takePage(more);
        }
    });
}

void PlaylistImport::lookUp(const QList<NamedSong>& songs)
{
    stop();
    m_wanted = songs.first(std::min(songs.size(), kMostSongs));
    m_found.resize(m_wanted.size());
    const int job = m_job;
    for (int i = 0; i < kTogether && job == m_job; ++i) {
        lookUpNext();
    }
}

void PlaylistImport::lookUpNext()
{
    if (m_next >= m_wanted.size()) {
        return;
    }
    const qsizetype index = m_next++;
    const NamedSong& song = m_wanted.at(index);
    m_catalogue.searchSongs(QString(song.title + u' ' + firstArtist(song.artist)).trimmed())
        .then(this, [this, index, job = m_job](const SongPage& page) {
            if (job == m_job) {
                take(index, page);
            }
        });
}

void PlaylistImport::take(qsizetype index, const SongPage& page)
{
    if (page.error == CatalogueError::Offline || page.error == CatalogueError::Refused) {
        end(page.error);
        return;
    }
    if (const std::optional<Song> song = bestFor(m_wanted.at(index), page.songs)) {
        m_found[index] = *song;
    }
    ++m_done;
    if (m_done < m_wanted.size()) {
        const int job = m_job;
        Q_EMIT moved();
        if (job == m_job) {
            lookUpNext();
        }
        return;
    }
    for (qsizetype i = 0; i < m_wanted.size(); ++i) {
        if (m_found.at(i).id.isEmpty()) {
            m_missing.append(m_wanted.at(i));
        }
    }
    end(CatalogueError::None);
}

} // namespace olivia::services
