#include "fake_server.h"
#include "services/catalogue/youtube_music.h"
#include "services/catalogue/youtube_music_answers.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QSet>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia::services;
using olivia::core::Card;
using olivia::core::Credit;
using olivia::core::Kind;
using olivia::core::Page;
using olivia::core::Shelf;
using olivia::core::Song;

namespace {

QByteArray data(const char* name)
{
    QFile file(QStringLiteral(OLIVIA_TEST_DATA "/catalogue/") + QString::fromLatin1(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QStringList titles(const Page& page)
{
    QStringList titles;
    for (const Shelf& shelf : page.shelves) {
        titles.append(shelf.title);
    }
    return titles;
}

} // namespace

class CatalogueTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void readsSongsFromASearch()
    {
        const SongPage page = youtube_music::songsFromSearch(data("search.json"));
        QCOMPARE(page.error, CatalogueError::None);
        QCOMPARE(page.songs.size(), 2);
        const Song& first = page.songs.first();
        QCOMPARE(first.id, u"song0000001"_s);
        QCOMPARE(first.title, u"Lantern Season"_s);
        const QList<Credit> artists{
            {u"Mira Vale"_s, u"UCmira"_s}, {u"Kavi Anand"_s, u"UCkavi"_s}, {u"Juno Harrow"_s, {}}};
        QCOMPARE(first.artists, artists);
        QCOMPARE(first.artistNames(), u"Mira Vale, Kavi Anand, Juno Harrow"_s);
        QCOMPARE(first.album, (Credit{u"Harbour Lights"_s, u"MPREb_harbour"_s}));
        QCOMPARE(first.length, 249s);
        QVERIFY(first.cover.toString().contains(u"w120"_s));
        QVERIFY(first.explicitWords);
        // An artist without a page, no album, and longer than an hour.
        const Song& second = page.songs.last();
        QCOMPARE(second.artistNames(), u"Briar Finch"_s);
        QVERIFY(second.album.name.isEmpty());
        QCOMPARE(second.length, 3723s);
        QVERIFY(!second.explicitWords);
    }

    void aSearchThatFindsNothingIsNoError()
    {
        const SongPage page = youtube_music::songsFromSearch(data("search_nothing.json"));
        QCOMPARE(page.error, CatalogueError::None);
        QVERIFY(page.songs.isEmpty());
    }

    void readsSongsThatFollow()
    {
        const SongPage page = youtube_music::songsFromRadio(data("radio.json"));
        QCOMPARE(page.error, CatalogueError::None);
        QCOMPARE(page.next, u"page-two"_s);
        QCOMPARE(page.songs.size(), 3); // the one that cannot be played is left out
        QCOMPARE(page.songs.at(0).album.name, u"Harbour Lights"_s);
        QCOMPARE(page.songs.at(1).artistNames(), u"Juno Harrow"_s); // not the views and likes
        QCOMPARE(page.songs.at(1).length, 234s);
        QVERIFY(page.songs.at(2).explicitWords);

        const SongPage more = youtube_music::songsFromRadio(data("radio_more.json"));
        QCOMPARE(more.error, CatalogueError::None);
        QCOMPARE(more.songs.size(), 1);
        QVERIFY(more.next.isEmpty());
    }

    void readsAnAlbum()
    {
        const PageAnswer answer = youtube_music::pageFrom(data("album.json"), u"MPREb_page001"_s);
        QCOMPARE(answer.error, CatalogueError::None);
        const Page& page = answer.page;
        QCOMPARE(page.about.kind, Kind::Album);
        QCOMPARE(page.about.id, u"MPREb_page001"_s);
        QCOMPARE(page.about.title, u"Little Bells"_s);
        QCOMPARE(page.about.line, u"2013"_s);
        QCOMPARE(page.artists, (QList<Credit>{{u"Quiet Bells"_s, u"UCpage002"_s}}));
        QCOMPARE(page.songs().size(), 3);
        for (const Song& song : page.songs()) {
            QVERIFY(!song.artists.isEmpty());
            QVERIFY(!song.artistNames().contains(u"plays"_s));
            QCOMPARE(song.album, (Credit{u"Little Bells"_s, u"MPREb_page001"_s}));
            QCOMPARE(song.cover, page.about.picture);
            QVERIFY(song.length > 60s);
        }
        QVERIFY(titles(page).contains(u"Other versions"_s));
        QCOMPARE(page.shelves.last().cards.first().kind, Kind::Album);
    }

    void readsAnArtist()
    {
        const PageAnswer answer = youtube_music::pageFrom(data("artist.json"), u"UCpage001"_s);
        QCOMPARE(answer.error, CatalogueError::None);
        const Page& page = answer.page;
        QCOMPARE(page.about.kind, Kind::Artist);
        QCOMPARE(page.about.line, u"72.4M monthly audience"_s);
        QVERIFY(page.about.picture.isValid());
        QVERIFY(page.radio.contains(u" RDEM"_s));
        QCOMPARE(titles(page).first(), u"Top songs"_s);
        QCOMPARE(page.songs().size(), 3);
        QVERIFY(!page.songs().first().album.name.isEmpty());
        for (const Shelf& shelf : page.shelves) {
            if (shelf.title == u"Albums"_s) {
                QCOMPARE(shelf.cards.first().kind, Kind::Album);
                QVERIFY(shelf.cards.first().id.startsWith(u"MPRE"_s));
                QVERIFY(shelf.cards.first().picture.isValid());
            } else if (shelf.title == u"Videos"_s) {
                QVERIFY(shelf.cards.first().song.has_value());
                QVERIFY(!shelf.cards.first().song->artists.isEmpty());
            } else if (shelf.title == u"Fans might also like"_s) {
                QCOMPARE(shelf.cards.first().kind, Kind::Artist);
            }
        }
        QVERIFY(titles(page).contains(u"Fans might also like"_s));
    }

    void aLongPlaylistGoesOn()
    {
        const PageAnswer first = youtube_music::pageFrom(data("playlist.json"), u"VLPLpage001"_s);
        QCOMPARE(first.page.about.kind, Kind::Playlist);
        QCOMPARE(first.page.songs().size(), 3);
        QCOMPARE(first.page.next, u"token-more"_s);
        const PageAnswer second = youtube_music::morePageFrom(data("playlist_more.json"));
        QCOMPARE(second.error, CatalogueError::None);
        QCOMPARE(second.page.songs().size(), 3);
        QCOMPARE(second.page.next, u"token-more"_s);
    }

    void readsResultsOfEveryKind()
    {
        const PageAnswer mixed = youtube_music::mixedResultsFrom(data("search_all.json"));
        QCOMPARE(mixed.error, CatalogueError::None);
        QVERIFY(mixed.page.best.has_value());
        QCOMPARE(mixed.page.best->kind, Kind::Album);
        const QStringList kinds{u"Artists"_s, u"Albums"_s, u"Playlists"_s};
        QCOMPARE(titles(mixed.page), kinds);
        for (const Shelf& shelf : mixed.page.shelves) {
            for (const Card& card : shelf.cards) {
                QVERIFY(!card.title.isEmpty() && !card.id.isEmpty() && card.picture.isValid());
                QVERIFY(!card.line.startsWith(u"Album"_s) && !card.line.startsWith(u"\u2022"_s));
            }
        }
        const PageAnswer albums = youtube_music::resultsFrom(data("search_albums.json"));
        QCOMPARE(albums.page.shelves.first().cards.size(), 3);
        QCOMPARE(albums.page.next, u"token-more"_s);
        const PageAnswer none = youtube_music::resultsFrom(data("search_nothing.json"));
        QCOMPARE(none.error, CatalogueError::None);
        QVERIFY(none.page.shelves.isEmpty());
    }

    void readsTheCharts()
    {
        const PageAnswer charts = youtube_music::pageFrom(data("charts.json"), u"FEmusic_charts"_s);
        const QStringList shelves{u"Video charts"_s, u"Languages"_s, u"Top artists"_s};
        QCOMPARE(titles(charts.page), shelves);
        QCOMPARE(charts.page.shelves.last().cards.first().kind, Kind::Artist);
    }

    void findsTheTopSongsAndTheCountries()
    {
        const youtube_music::Charts charts = youtube_music::chartsFrom(data("charts.json"));
        QVERIFY(charts.songsPage.startsWith(u"VL"_s));
        QCOMPARE(charts.country, u"IN"_s);
        const QStringList countries{u"IN"_s, u"ZZ"_s, u"NO"_s};
        QCOMPARE(charts.countries, countries);
        QVERIFY(youtube_music::chartsFrom("{}").songsPage.isEmpty());
    }

    void readsMoodsWithTheWordThatOpensThem()
    {
        const PageAnswer moods = youtube_music::pageFrom(data("moods.json"), u"FEmusic_moods_and_genres"_s);
        const QStringList shelves{u"Moods & moments"_s, u"Genres"_s};
        QCOMPARE(titles(moods.page), shelves);
        const olivia::core::Card calm = moods.page.shelves.first().cards.first();
        QCOMPARE(calm.kind, Kind::Mood);
        QCOMPARE(calm.title, u"Calm"_s);
        QCOMPARE(calm.id, u"FEmusic_moods_and_genres_category ggMPc3Rpbmc"_s);
    }

    void readsSuggestions()
    {
        const QStringList words{u"lantern season"_s, u"land of rain"_s};
        QCOMPARE(youtube_music::suggestions(data("suggestions.json")).words, words);
    }

    void anUnknownAnswerIsSaidToBeOne()
    {
        for (const QByteArray& answer :
             {QByteArray(), QByteArray("<html>"), QByteArray("[]"), QByteArray("{}")}) {
            QCOMPARE(youtube_music::songsFromSearch(answer).error, CatalogueError::Changed);
            QCOMPARE(youtube_music::songsFromRadio(answer).error, CatalogueError::Changed);
        }
        QCOMPARE(youtube_music::suggestions("<html>").error, CatalogueError::Changed);
        // Rows are there, but none can be read as a song.
        QByteArray renamed = data("search.json");
        renamed.replace("playlistItemData", "somethingElse");
        QCOMPARE(youtube_music::songsFromSearch(renamed).error, CatalogueError::Changed);
    }

    void anUnknownPageIsSaidToBeOne()
    {
        for (const QByteArray& answer :
             {QByteArray("{}"), QByteArray("<html>"), QByteArray("{\"contents\":[]}")}) {
            QCOMPARE(youtube_music::pageFrom(answer, u"UC1"_s).error, CatalogueError::Changed);
            QCOMPARE(youtube_music::morePageFrom(answer).error, CatalogueError::Changed);
            QCOMPARE(youtube_music::resultsFrom(answer).error, CatalogueError::Changed);
            QCOMPARE(youtube_music::mixedResultsFrom(answer).error, CatalogueError::Changed);
        }
    }

    void asksWithoutTellingWhoAsks()
    {
        FakeServer server({.body = data("radio.json")});
        YouTubeMusic music(m_network, u"IN"_s, server.address(u"/v1/"_s));
        QFuture<SongPage> future = music.songsLike(u"song0000001"_s);
        QTRY_VERIFY(future.isFinished());
        QCOMPARE(future.result().songs.size(), 2); // without the song it began from
        QVERIFY(server.lastHead().startsWith("POST /v1/next?"));
        QVERIFY(!server.lastHead().toLower().contains("cookie"));
        QVERIFY(!server.lastHead().toLower().contains("olivia"));
        const QJsonObject question = QJsonDocument::fromJson(server.lastBody()).object();
        QCOMPARE(question.value(u"playlistId").toString(), u"RDAMVMsong0000001"_s);
        QCOMPARE(question.value(u"context")[u"client"][u"gl"].toString(), u"IN"_s);
    }

    void saysWhatWentWrong_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<CatalogueError>("error");
        QTest::newRow("too many") << 429 << CatalogueError::Refused;
        QTest::newRow("forbidden") << 403 << CatalogueError::Refused;
        QTest::newRow("their fault") << 503 << CatalogueError::Refused;
        QTest::newRow("moved away") << 404 << CatalogueError::Changed;
    }

    void saysWhatWentWrong()
    {
        QFETCH(const int, status);
        QFETCH(const CatalogueError, error);
        FakeServer server({.status = status, .body = "{}"});
        YouTubeMusic music(m_network, {}, server.address(u"/v1/"_s));
        QFuture<SongPage> future = music.searchSongs(u"x"_s);
        QTRY_VERIFY(future.isFinished());
        QCOMPARE(future.result().error, error);
    }

    void saysWhenItCannotBeReached()
    {
        QUrl nobody;
        {
            FakeServer server({});
            nobody = server.address(u"/v1/"_s);
        }
        YouTubeMusic music(m_network, {}, nobody);
        QFuture<Suggestions> future = music.suggest(u"x"_s);
        QTRY_VERIFY(future.isFinished());
        QCOMPARE(future.result().error, CatalogueError::Offline);
    }

    // As the test below.
    void theServicesPagesStillReadThisWay()
    {
        if (!qEnvironmentVariableIsSet("OLIVIA_LIVE")) {
            QSKIP("set OLIVIA_LIVE=1 to ask the real service");
        }
        constexpr int kPatienceMs = 20000;
        YouTubeMusic music(m_network, u"IN"_s);
        QFuture<PageAnswer> mixed = music.searchAll(u"daft punk"_s);
        QFuture<PageAnswer> playlists = music.search(u"greatest songs"_s, Kind::Playlist);
        QFuture<PageAnswer> albums = music.search(u"discovery"_s, Kind::Album);
        QFuture<PageAnswer> artists = music.search(u"daft punk"_s, Kind::Artist);
        QTRY_VERIFY_WITH_TIMEOUT(mixed.isFinished() && playlists.isFinished() && albums.isFinished() &&
                                     artists.isFinished(),
                                 kPatienceMs);
        for (const QFuture<PageAnswer>& one : {mixed, playlists, albums, artists}) {
            QCOMPARE(one.result().error, CatalogueError::None);
            QVERIFY(!one.result().page.shelves.isEmpty());
        }
        QVERIFY(mixed.result().page.best.has_value());
        QFuture<PageAnswer> more = music.morePage(albums.result().page.next);
        QFuture<PageAnswer> album = music.open(albums.result().page.shelves.first().cards.first().id);
        QFuture<PageAnswer> artist = music.open(artists.result().page.shelves.first().cards.first().id);
        QFuture<PageAnswer> list = music.open(playlists.result().page.shelves.first().cards.first().id);
        QTRY_VERIFY_WITH_TIMEOUT(
            more.isFinished() && album.isFinished() && artist.isFinished() && list.isFinished(), kPatienceMs);
        QVERIFY(!more.result().page.shelves.isEmpty());
        for (const QFuture<PageAnswer>& one : {album, artist, list}) {
            const Page page = one.result().page;
            qInfo().noquote() << page.about.title << "|" << page.about.line << "| songs"
                              << page.songs().size() << "|" << titles(page).join(u", "_s);
            QVERIFY(!page.songs().isEmpty());
            QVERIFY(page.about.picture.isValid());
        }
        QFuture<SongPage> radio = music.radio(artist.result().page.radio);
        QTRY_VERIFY_WITH_TIMEOUT(radio.isFinished(), kPatienceMs);
        QVERIFY(radio.result().songs.size() > 20);
    }

    void theRealChartsAndMoodsCanBeRead()
    {
        if (!qEnvironmentVariableIsSet("OLIVIA_LIVE")) {
            QSKIP("set OLIVIA_LIVE=1 to ask the real service");
        }
        constexpr int kPatienceMs = 20000;
        YouTubeMusic music(m_network, u"IN"_s);
        QFuture<ChartAnswer> own = music.chart({});
        QFuture<ChartAnswer> other = music.chart(u"NO"_s);
        QFuture<PageAnswer> newest = music.newMusic();
        QFuture<PageAnswer> moods = music.moods();
        QTRY_VERIFY_WITH_TIMEOUT(
            own.isFinished() && other.isFinished() && newest.isFinished() && moods.isFinished(), kPatienceMs);
        QCOMPARE(own.result().country, u"IN"_s);
        QCOMPARE(other.result().country, u"NO"_s);
        QVERIFY(own.result().songs.size() > 20 && other.result().songs.size() > 20);
        QVERIFY(own.result().songs != other.result().songs);
        QVERIFY(own.result().countries.size() > 40);
        const Page news = newest.result().page;
        QVERIFY(std::ranges::any_of(news.shelves, [](const olivia::core::Shelf& shelf) {
            return !shelf.cards.isEmpty() && shelf.cards.first().kind == Kind::Album;
        }));
        QVERIFY(moods.result().page.shelves.size() > 1);
        QFuture<PageAnswer> mood = music.open(moods.result().page.shelves.first().cards.first().id);
        QTRY_VERIFY_WITH_TIMEOUT(mood.isFinished(), kPatienceMs);
        QVERIFY(!mood.result().page.about.title.isEmpty());
        QVERIFY(!mood.result().page.shelves.isEmpty());
    }

    // Asks the real service; by hand, since it needs the internet: OLIVIA_LIVE=1.
    void theServiceStillAnswersThisWay()
    {
        if (!qEnvironmentVariableIsSet("OLIVIA_LIVE")) {
            QSKIP("set OLIVIA_LIVE=1 to ask the real service");
        }
        constexpr int kPatienceMs = 20000;
        YouTubeMusic music(m_network, u"IN"_s);
        QFuture<SongPage> found = music.searchSongs(u"get lucky daft punk"_s);
        QTRY_VERIFY_WITH_TIMEOUT(found.isFinished(), kPatienceMs);
        QCOMPARE(found.result().error, CatalogueError::None);
        QVERIFY(found.result().songs.size() > 5);
        const Song seed = found.result().songs.first();

        QFuture<SongPage> like = music.songsLike(seed.id);
        QFuture<Suggestions> words = music.suggest(u"daft"_s);
        QTRY_VERIFY_WITH_TIMEOUT(like.isFinished() && words.isFinished(), kPatienceMs);
        QVERIFY(words.result().words.size() > 2);
        const SongPage first = like.result();
        QVERIFY(first.songs.size() > 20);
        QVERIFY(!first.next.isEmpty());
        QFuture<SongPage> more = music.more(first.next);
        QTRY_VERIFY_WITH_TIMEOUT(more.isFinished(), kPatienceMs);
        const SongPage second = more.result();
        QCOMPARE(second.error, CatalogueError::None);
        QVERIFY(!second.songs.isEmpty());

        QSet<QString> ids;
        int albums = 0;
        for (const Song& song : first.songs + second.songs) {
            QVERIFY2(!song.artists.isEmpty() && song.length > 0s && song.cover.isValid(),
                     qPrintable(song.title));
            ids.insert(song.id);
            albums += song.album.name.isEmpty() ? 0 : 1;
        }
        qInfo().noquote() << "seed" << seed.title << "|" << seed.artistNames() << "| pages"
                          << first.songs.size() << second.songs.size() << "| different" << ids.size()
                          << "| with album" << albums;
        for (int i = 0; i < 6; ++i) {
            qInfo().noquote() << "  " << first.songs.at(i).title << "|" << first.songs.at(i).artistNames()
                              << "|" << first.songs.at(i).album.name << "|"
                              << first.songs.at(i).length.count();
        }
    }

private:
    QNetworkAccessManager m_network;
};

QTEST_GUILESS_MAIN(CatalogueTest)
#include "tst_catalogue.moc"
