#include "fake_catalogue.h"
#include "services/home/home_music.h"
#include "services/library/library.h"

#include <QSignalSpy>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia::services;
using olivia::core::Card;
using olivia::core::Song;

namespace {

Song song(const QString& id, const QString& artist)
{
    Song song;
    song.id = id;
    song.title = u"Title of "_s + id;
    song.artists = {{artist, {}}};
    song.cover = QUrl(u"https://example.org/"_s + id);
    return song;
}

} // namespace

class HomeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_catalogue = std::make_unique<FakeCatalogue>();
        m_library = std::make_unique<Library>(u":memory:"_s);
        m_home = std::make_unique<HomeMusic>(*m_catalogue, *m_library);
    }

    void aFirstTimeShowsWhatIsPopular()
    {
        m_catalogue->charts = {.songs = {song(u"a"_s, u"Mira Vale"_s)}, .country = u"IN"_s};
        m_home->refresh();
        QVERIFY(m_home->isFirstTime());
        QTRY_VERIFY(!m_home->isWaiting());
        QCOMPARE(m_home->popular().size(), 1);
        QCOMPARE(m_home->popularIn(), u"IN"_s);
        QVERIFY(m_catalogue->asked.isEmpty());
    }

    void mixesAreMadeOneAfterAnotherAndKeptForTheDay()
    {
        hear();
        m_home->refresh();
        QVERIFY(!m_home->isFirstTime());
        QVERIFY(m_home->isWaitingForBecause());
        QVERIFY(m_home->isWaitingForMixes());
        QCOMPARE(m_catalogue->asked.size(), 1);
        answerAll(3);
        QVERIFY(!m_home->isWaiting());
        const QList<Card> mixes = m_home->mixes();
        QCOMPARE(mixes.size(), 2);
        QCOMPARE(mixes.first().title, u"Mira Vale mix"_s);
        QCOMPARE(mixes.first().line, u"Kavi Anand, Oda Lind"_s);
        QCOMPARE(mixes.first().songs.size(), 3);
        QCOMPARE(m_home->becauseOf(), u"Ida Berg"_s);
        QCOMPARE(m_home->because().size(), 2);

        // Another start on the same day asks for nothing.
        m_home = std::make_unique<HomeMusic>(*m_catalogue, *m_library);
        m_home->refresh();
        QCOMPARE(m_catalogue->asked.size(), 3);
        QCOMPARE(m_home->mixes(), mixes);
        QCOMPARE(m_home->because().size(), 2);
    }

    void whatIsNotForTheListenerLeavesTheMixes()
    {
        hear();
        m_home->refresh();
        answerAll(3);
        m_library->setNotForMe(song(u"x"_s, u"Kavi Anand"_s));
        m_home->refresh();
        QCOMPARE(m_home->mixes().first().songs.size(), 2);
        QCOMPARE(m_home->because().size(), 1);
    }

    void whatIsHiddenStaysAwayUntilItIsShownAgain()
    {
        using Shelf = HiddenSuggestions::Shelf;
        hear();
        m_home->refresh();
        answerAll(3);
        HiddenSuggestions& hidden = m_library->hiddenOnHome();
        const Card song = m_home->because().first();
        hidden.setHidden(song, true);
        QCOMPARE(m_home->because().size(), 1);
        const Card mix = m_home->mixes().first();
        hidden.setHidden(mix, true);
        QCOMPARE(m_home->mixes().size(), 1);
        QVERIFY(hidden.isMixHidden(mix.songs.first()));
        hidden.setHidden(Shelf::Because, true);
        QVERIFY(m_home->because().isEmpty());
        QVERIFY(!m_home->isWaitingForBecause());
        QCOMPARE(hidden.cards(), 2);
        QCOMPARE(hidden.shelves(), 1);
        QCOMPARE(HiddenSuggestions(m_library->store()).cards(), 2);
        hidden.setHidden(mix, false);
        QCOMPARE(m_home->mixes().size(), 2);
        hidden.showAll();
        QCOMPARE(m_home->because().size(), 2);
        QCOMPARE(HiddenSuggestions(m_library->store()).shelves(), 0);
    }

    void aMixOfAnArtistTurnedAwayIsNotRenamed()
    {
        hear();
        m_home->refresh();
        answerAll(3);
        m_library->setNotForMe(
            Card{.kind = olivia::core::Kind::Artist, .id = u"UC1"_s, .title = u"Mira Vale"_s});
        m_home->refresh();
        const QList<Card> mixes = m_home->mixes();
        QVERIFY(std::ranges::none_of(mixes, [](const Card& mix) { return mix.title.startsWith(u"Kavi"_s); }));
    }

    void withoutAnAnswerItStopsAsking()
    {
        hear();
        m_home->refresh();
        m_catalogue->answer(0, {.error = CatalogueError::Offline});
        QTRY_COMPARE(m_home->error(), CatalogueError::Offline);
        QVERIFY(!m_home->isWaiting());
        QVERIFY(!m_home->isWaitingForMixes());
        QCOMPARE(m_catalogue->asked.size(), 1);
        QCOMPARE(m_home->recent().size(), 2);
        m_home->refresh();
        QCOMPARE(m_catalogue->asked.size(), 2);
        QCOMPARE(m_home->error(), CatalogueError::None);
    }

    void anOwnFileIsLookedUpByItsName()
    {
        m_catalogue->found.songs = {song(u"known"_s, u"Ida Berg"_s)};
        Song file = m_catalogue->found.songs.first();
        file.id = u"file:1"_s;
        m_library->addPlay(file, 60s, QDateTime::currentDateTime());
        m_home->refresh();
        QTRY_COMPARE(m_catalogue->asked, QStringList{u"known"_s});
        answerAll(1);
        QCOMPARE(m_home->becauseOf(), u"Ida Berg"_s);
        QCOMPARE(m_home->error(), CatalogueError::None);
    }

    void anOwnFileNobodyKnowsDoesNotStopTheMixes()
    {
        hear();
        Song file = song(u"file:1"_s, u"Nobody Known"_s);
        m_library->addPlay(file, 60s, QDateTime::currentDateTime().addSecs(60));
        m_home->refresh();
        QTRY_COMPARE(m_catalogue->asked.size(), 1);
        QVERIFY(!m_catalogue->asked.first().startsWith(u"file:"_s));
        QCOMPARE(m_home->error(), CatalogueError::None);
        QVERIFY(m_home->isWaitingForMixes());
    }

    void oneArtistIsNotAShelfOfMixes()
    {
        m_library->addPlay(song(u"a"_s, u"Mira Vale"_s), 60s, QDateTime::currentDateTime());
        m_home->refresh();
        answerAll(1);
        QVERIFY(!m_home->isWaiting());
        QVERIFY(m_home->mixes().isEmpty());
        QCOMPARE(m_home->because().size(), 2);
    }

private:
    void hear()
    {
        const QDateTime now = QDateTime::currentDateTime();
        m_library->addPlay(song(u"a"_s, u"Mira Vale"_s), 60s, now.addSecs(-120));
        m_library->addPlay(song(u"a"_s, u"Mira Vale"_s), 60s, now.addSecs(-90));
        m_library->addPlay(song(u"b"_s, u"Ida Berg"_s), 60s, now);
    }
    void answerAll(int count)
    {
        for (int i = 0; i < count; ++i) {
            QTRY_COMPARE(m_catalogue->asked.size(), i + 1);
            m_catalogue->answer(i, {.songs = {song(u"x"_s, u"Kavi Anand"_s), song(u"y"_s, u"Oda Lind"_s)}});
        }
        QTRY_VERIFY(!m_home->isWaiting());
    }

    std::unique_ptr<FakeCatalogue> m_catalogue;
    std::unique_ptr<Library> m_library;
    std::unique_ptr<HomeMusic> m_home;
};

QTEST_GUILESS_MAIN(HomeTest)
#include "tst_home.moc"
