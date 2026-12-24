#include "services/lyrics/song_lyrics.h"

#include "services/library/store.h"

#include <QDateTime>
#include <QSqlQuery>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

/// Lyrics that nobody had written down are looked for again after this.
constexpr int kDaysUntilAgain = 14;

/// As the library keeps it.
enum Kind : int
{
    Nothing = 0,
    Words = 1,
    Instrumental = 2,
};

} // namespace

SongLyrics::SongLyrics(Store& store, LyricsService& service, QObject* parent)
    : QObject(parent)
    , m_store(store)
    , m_service(service)
{}

SongLyrics::~SongLyrics() = default;

SongLyrics::State SongLyrics::state(const QString& song) const
{
    return m_entries.value(song).state;
}

const core::Lyrics& SongLyrics::lyrics(const QString& song) const
{
    static const core::Lyrics kNone;
    const auto entry = m_entries.constFind(song);
    return entry == m_entries.constEnd() ? kNone : entry->lyrics;
}

void SongLyrics::look(const core::Song& song)
{
    const State now = state(song.id);
    if (song.id.isEmpty() || core::isRadio(song.id) || now == State::Looking || now == State::Found ||
        now == State::None || read(song.id)) {
        return;
    }
    if (m_offline) {
        set(song.id, State::Offline);
        return;
    }
    set(song.id, State::Looking);
    m_service.versionsOf(song).then(this,
                                    [this, song](const LyricsAnswer& answer) { onAnswer(song, answer); });
}

void SongLyrics::onAnswer(const core::Song& song, const LyricsAnswer& answer)
{
    if (state(song.id) != State::Looking) {
        return;
    }
    if (answer.error != LyricsError::None) {
        set(song.id, answer.error == LyricsError::Offline ? State::Offline : State::Failed);
        return;
    }
    const core::Lyrics lyrics = bestLyrics(song, answer.found).value_or(core::Lyrics());
    keep(song, lyrics, false);
    set(song.id, lyrics.isEmpty() ? State::None : State::Found, lyrics);
}

void SongLyrics::choose(const core::Song& song, const core::Lyrics& lyrics)
{
    keep(song, lyrics, true);
    set(song.id, lyrics.isEmpty() ? State::None : State::Found, lyrics);
}

QFuture<LyricsAnswer> SongLyrics::search(const QString& words)
{
    if (m_offline) {
        return QtFuture::makeReadyValueFuture(LyricsAnswer{.found = {}, .error = LyricsError::Offline});
    }
    return m_service.search(words);
}

void SongLyrics::setOffline(bool offline)
{
    m_offline = offline;
}

bool SongLyrics::read(const QString& song)
{
    QSqlQuery query = m_store.prepared(u"SELECT kind, words, at, chosen FROM lyrics WHERE song = ?"_s);
    query.addBindValue(song);
    if (!m_store.run(query) || !query.next()) {
        return false;
    }
    const int kind = query.value(0).toInt();
    const QDateTime at = QDateTime::fromSecsSinceEpoch(query.value(2).toLongLong());
    const bool old = at.daysTo(QDateTime::currentDateTime()) >= kDaysUntilAgain;
    if (kind == Kind::Nothing && old && !m_offline && !query.value(3).toBool()) {
        return false;
    }
    core::Lyrics lyrics = core::lyricsOf(query.value(1).toString());
    lyrics.instrumental = kind == Kind::Instrumental;
    set(song, lyrics.isEmpty() ? State::None : State::Found, lyrics);
    return true;
}

void SongLyrics::keep(const core::Song& song, const core::Lyrics& lyrics, bool chosen)
{
    m_store.begin();
    m_store.keepSong(song);
    QSqlQuery query = m_store.prepared(
        u"INSERT OR REPLACE INTO lyrics (song, kind, words, at, chosen) VALUES (?, ?, ?, ?, ?)"_s);
    query.addBindValue(song.id);
    query.addBindValue(static_cast<int>(lyrics.instrumental ? Kind::Instrumental
                                        : lyrics.isEmpty()  ? Kind::Nothing
                                                            : Kind::Words));
    // An empty text, not none at all: the column needs one.
    query.addBindValue(lyrics.isEmpty() ? u""_s : lyrics.text());
    query.addBindValue(QDateTime::currentSecsSinceEpoch());
    query.addBindValue(chosen);
    m_store.run(query);
    m_store.commit();
}

void SongLyrics::set(const QString& song, State state, const core::Lyrics& lyrics)
{
    m_entries.insert(song, {.state = state, .lyrics = lyrics});
    Q_EMIT changed(song);
}

} // namespace olivia::services
