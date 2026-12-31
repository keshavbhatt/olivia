#include "services/home/home_music.h"

#include "core/music/picks.h"
#include "services/catalogue/match.h"
#include "services/library/library.h"

#include <QSet>

#include <algorithm>
#include <chrono>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

using core::Card;
using core::Kind;
using core::Song;

namespace {

constexpr auto kNewFor = 6h;
constexpr int kRecent = 30;
constexpr int kNamesInLine = 3;
/// Lists of the last days stand in until today's are there.
constexpr int kStandInDays = 7;

const QString kBecause = u"because"_s;

QString mixName(int number)
{
    return u"mix %1"_s.arg(number);
}

QString artistOf(const Song& song)
{
    return song.artists.isEmpty() ? QString() : song.artists.first().name;
}

QList<Card> cardsOf(const QList<Song>& songs)
{
    QList<Card> cards;
    cards.reserve(songs.size());
    for (const Song& song : songs) {
        cards.append(cardOf(song));
    }
    return cards;
}

/// The others in a mix than the one it is named after.
QString othersIn(const QList<Song>& songs)
{
    const QString own = artistOf(songs.first());
    QStringList names;
    for (const Song& song : songs) {
        const QString name = artistOf(song);
        if (!name.isEmpty() && name != own && !names.contains(name) && names.size() < kNamesInLine) {
            names.append(name);
        }
    }
    return names.join(u", "_s);
}

} // namespace

HomeMusic::HomeMusic(Catalogue& catalogue, Library& library, QObject* parent)
    : QObject(parent)
    , m_catalogue(catalogue)
    , m_library(library)
{}

HomeMusic::~HomeMusic() = default;

void HomeMusic::refresh()
{
    m_error = CatalogueError::None;
    m_firstTime = m_library.likedCount() == 0 && m_library.recentlyPlayed(1).isEmpty();
    m_wanted.clear();
    if (m_firstTime) {
        m_because.clear();
        m_mixes.clear();
        askForFirstTime();
    } else {
        m_because.clear();
        m_mixes.clear();
        if (m_library.learns()) {
            readBecause();
            readMixes();
        }
        askForNew();
        askNext();
    }
    Q_EMIT changed();
}

void HomeMusic::lookAnew()
{
    m_new.clear();
    m_popular = {};
    m_moods.clear();
    refresh();
}

void HomeMusic::askForFirstTime()
{
    if (m_askingFirst > 0) {
        return;
    }
    if (m_popular.songs.isEmpty()) {
        ++m_askingFirst;
        m_catalogue.chart({}).then(this, [this](const ChartAnswer& answer) {
            --m_askingFirst;
            m_popular = answer;
            note(answer.error);
        });
    }
    if (m_moods.isEmpty()) {
        ++m_askingFirst;
        m_catalogue.moods().then(this, [this](const PageAnswer& answer) {
            --m_askingFirst;
            if (!answer.page.shelves.isEmpty()) {
                m_moods = answer.page.shelves.first().cards;
            }
            note(answer.error);
        });
    }
}

void HomeMusic::askForNew()
{
    const QDateTime now = QDateTime::currentDateTime();
    if (m_askingNew || (!m_new.isEmpty() && m_newSince > now.addDuration(-kNewFor))) {
        return;
    }
    m_askingNew = true;
    m_catalogue.newMusic().then(this, [this, now](const PageAnswer& answer) {
        m_askingNew = false;
        for (const core::Shelf& shelf : answer.page.shelves) {
            if (!shelf.cards.isEmpty() && shelf.cards.first().kind == Kind::Album) {
                m_new = shelf.cards;
                m_newSince = now;
                break;
            }
        }
        note(answer.error);
    });
}

void HomeMusic::note(CatalogueError error)
{
    if (error != CatalogueError::None) {
        m_error = error;
    }
    Q_EMIT changed();
}

QList<Song> HomeMusic::kept(const QString& name, const QDateTime& since) const
{
    QList<Song> songs = m_library.list(name, since);
    if (!songs.isEmpty() && m_library.isNotForMe(songs.first())) {
        return {}; // it is named after what is not wanted any more
    }
    songs.removeIf([this](const Song& song) { return m_library.isNotForMe(song); });
    return songs;
}

void HomeMusic::readBecause()
{
    const QDateTime today = QDate::currentDate().startOfDay();
    m_because = kept(kBecause, today);
    if (m_because.isEmpty()) {
        m_because = kept(kBecause, today.addDays(-kStandInDays));
        const QList<Song> last = m_library.lastLearned();
        if (!last.isEmpty() && !m_library.isNotForMe(last.first()) && m_asking != kBecause) {
            m_wanted.append({.name = kBecause, .seed = last.first()});
        }
    }
}

void HomeMusic::readMixes()
{
    const QDateTime today = QDate::currentDate().startOfDay();
    m_mixes.clear();
    QSet<QString> artists;
    QStringList missing;
    for (int number = 0; number < kMixes; ++number) {
        const QString name = mixName(number);
        const QList<Song> songs = kept(name, today);
        if (!songs.isEmpty()) {
            m_mixes.insert(name, songs);
            artists.insert(artistOf(songs.first()));
        } else if (name != m_asking) {
            missing.append(name);
        }
    }

    QList<Song> seeds = m_library.favourites(kMixes * 2);
    seeds.removeIf([this, &artists](const Song& song) {
        return artists.contains(artistOf(song)) || m_library.isNotForMe(song) ||
               m_library.hiddenOnHome().isMixHidden(song);
    });
    if (m_mixes.size() + seeds.size() < kLeastMixes) {
        return;
    }
    for (qsizetype i = 0; i < std::min(missing.size(), seeds.size()); ++i) {
        const QString& name = missing.at(i);
        m_wanted.append({.name = name, .seed = seeds.at(i)});
        if (const QList<Song> before = kept(name, today.addDays(-kStandInDays)); !before.isEmpty()) {
            m_mixes.insert(name, before);
        }
    }
}

void HomeMusic::askNext()
{
    if (!m_asking.isEmpty() || m_wanted.isEmpty()) {
        return;
    }
    const Wanted wanted = m_wanted.takeFirst();
    m_asking = wanted.name;
    songsLike(m_catalogue, wanted.seed, this).then(this, [this, wanted](const SongPage& page) {
        onSongs(wanted, page);
    });
}

void HomeMusic::onSongs(const Wanted& wanted, const SongPage& page)
{
    m_asking.clear();
    if (page.error != CatalogueError::None) {
        // The next one would not fare better.
        m_wanted.clear();
        note(page.error);
        return;
    }
    if (m_firstTime) {
        return; // the history was cleared meanwhile
    }
    QList<Song> candidates = page.songs;
    candidates.removeIf([this](const Song& song) { return m_library.isNotForMe(song); });
    candidates =
        core::favouredFirst(candidates, [this](const Song& song) { return m_library.isFavoured(song); });
    const QList<Song> songs =
        (QList<Song>{wanted.seed} + core::picksFrom(candidates, {wanted.seed})).mid(0, kMixSongs);
    if (songs.size() > 1) {
        m_library.keepList(wanted.name, songs);
        if (wanted.name == kBecause) {
            m_because = songs;
        } else {
            m_mixes.insert(wanted.name, songs);
        }
    }
    askNext();
    Q_EMIT changed();
}

bool HomeMusic::isWaiting() const
{
    return m_askingFirst > 0 || m_askingNew || !m_asking.isEmpty();
}

bool HomeMusic::isWaitingForMixes() const
{
    const auto isMix = [](const QString& name) { return !name.isEmpty() && name != kBecause; };
    return !m_library.hiddenOnHome().isHidden(Shelf::Mixes) && mixes().isEmpty() &&
           (isMix(m_asking) ||
            std::ranges::any_of(m_wanted, [&isMix](const Wanted& wanted) { return isMix(wanted.name); }));
}

bool HomeMusic::isWaitingForBecause() const
{
    return !m_library.hiddenOnHome().isHidden(Shelf::Because) && m_because.isEmpty() &&
           (m_asking == kBecause ||
            std::ranges::any_of(m_wanted, [](const Wanted& wanted) { return wanted.name == kBecause; }));
}

QList<Card> HomeMusic::mixes() const
{
    if (m_mixes.size() < kLeastMixes) {
        return {};
    }
    QList<Card> cards;
    for (const QList<Song>& songs : m_mixes) {
        cards.append({.kind = Kind::Playlist,
                      .id = QString(u"mix "_s + songs.first().id),
                      .title = tr("%1 mix").arg(artistOf(songs.first())),
                      .line = othersIn(songs),
                      .songs = songs});
    }
    return shown(Shelf::Mixes, cards);
}

QList<Card> HomeMusic::because() const
{
    return shown(Shelf::Because, cardsOf(m_because.mid(1)));
}

QString HomeMusic::becauseOf() const
{
    if (!m_because.isEmpty()) {
        return artistOf(m_because.first());
    }
    const QList<Song> last = m_library.lastLearned();
    return last.isEmpty() ? QString() : artistOf(last.first());
}

QList<Card> HomeMusic::recent() const
{
    return cardsOf(m_library.recentlyPlayed(kRecent));
}

QList<Card> HomeMusic::popular() const
{
    QList<Song> songs = m_popular.songs;
    songs.removeIf([this](const Song& song) { return m_library.isNotForMe(song); });
    return shown(Shelf::Popular, cardsOf(songs));
}

QList<Card> HomeMusic::newMusic() const
{
    return shown(Shelf::New, m_new);
}

QList<Card> HomeMusic::shown(Shelf shelf, const QList<Card>& cards) const
{
    const HiddenSuggestions& hidden = m_library.hiddenOnHome();
    return hidden.isHidden(shelf) ? QList<Card>() : hidden.without(cards);
}

} // namespace olivia::services
