#include "core/music/song_table.h"
#include "fake_catalogue.h"
#include "services/catalogue/match.h"
#include "services/library/library.h"
#include "services/library/playlist_import.h"

#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia::services;
using olivia::core::NamedSong;
using olivia::core::Song;

namespace {

Song song(const QString& id, const QString& title = {}, const QString& artist = u"Mira Vale"_s)
{
    Song song;
    song.id = id;
    song.title = title.isEmpty() ? QString(u"Title of "_s + id) : title;
    song.artists = {{artist, {}}};
    song.length = 200s;
    song.cover = QUrl(u"https://example.org/"_s + id);
    return song;
}

QStringList ids(const QList<Song>& songs)
{
    QStringList ids;
    for (const Song& one : songs) {
        ids.append(one.id);
    }
    return ids;
}

} // namespace

class PlaylistsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        open();
    }

    void playlistsAreThereAgain()
    {
        const qint64 folder = lists().addFolder(u"Work"_s);
        const qint64 id = lists().add({.name = u"Quiet water"_s,
                                       .folder = folder,
                                       .pinned = true,
                                       .link = u"VLPL1"_s,
                                       .imported = true},
                                      {song(u"a"_s), song(u"b"_s)});
        const qint64 later = lists().add({.name = u"Late trains"_s});
        open();
        QCOMPARE(lists().all().size(), 2);
        QCOMPARE(lists().all().first().id, later);
        const Playlists::Playlist kept = lists().playlist(id).value();
        const Playlists::Playlist expected{.id = id,
                                           .name = u"Quiet water"_s,
                                           .folder = folder,
                                           .pinned = true,
                                           .link = u"VLPL1"_s,
                                           .imported = true,
                                           .songs = 2};
        QCOMPARE(kept, expected);
        const QStringList both{u"a"_s, u"b"_s};
        QCOMPARE(ids(lists().songs(id)), both);
        QVERIFY(!lists().playlist(99).has_value());
    }

    void aSongIsInAPlaylistOnce()
    {
        const qint64 id = lists().add({.name = u"One"_s}, {song(u"a"_s)});
        const QSignalSpy changed(&lists(), &Playlists::songsChanged);
        QCOMPARE(lists().addSongs(id, {song(u"b"_s), song(u"a"_s), song(u"b"_s), song(u"c"_s)}), 2);
        const QStringList all{u"a"_s, u"b"_s, u"c"_s};
        QCOMPARE(ids(lists().songs(id)), all);
        QCOMPARE(lists().addSongs(id, {song(u"a"_s)}), 0);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(lists().with(u"b"_s), QSet<qint64>{id});
        QVERIFY(lists().with(u"z"_s).isEmpty());
    }

    void songsStandInTheOrderTheyAreGiven()
    {
        const qint64 id = lists().add({.name = u"One"_s}, {song(u"a"_s), song(u"b"_s), song(u"c"_s)});
        lists().setSongs(id, {song(u"c"_s), song(u"a"_s)});
        open();
        const QStringList left{u"c"_s, u"a"_s};
        QCOMPARE(ids(lists().songs(id)), left);
    }

    void fourCoversStandForAPlaylist()
    {
        Song twin = song(u"twin"_s);
        twin.cover = song(u"a"_s).cover;
        const qint64 id = lists().add(
            {.name = u"One"_s}, {song(u"a"_s), twin, song(u"b"_s), song(u"c"_s), song(u"d"_s), song(u"e"_s)});
        const QStringList faces{u"a"_s, u"b"_s, u"c"_s, u"d"_s};
        QCOMPARE(ids(lists().faces(id)), faces);
    }

    void foldersHoldPlaylistsButDoNotTakeThemAlong()
    {
        const qint64 work = lists().addFolder(u"Work"_s);
        QCOMPARE(lists().addFolder(u"work"_s), work);
        const qint64 id = lists().add({.name = u"One"_s, .folder = work});
        QCOMPARE(lists().folders().first().playlists, 1);
        lists().renameFolder(work, u"Office"_s);
        QCOMPARE(lists().folders().first().name, u"Office"_s);
        lists().removeFolder(work);
        QVERIFY(lists().folders().isEmpty());
        QCOMPARE(lists().playlist(id)->folder, Playlists::kNoFolder);
    }

    void aChosenPictureGoesWithItsPlaylist()
    {
        QImage wide(900, 500, QImage::Format_RGB32);
        wide.fill(Qt::darkCyan);
        const QUrl picture = lists().keepPicture(wide);
        QCOMPARE(QImage(picture.toLocalFile()).size(), QSize(500, 500));
        const qint64 id = lists().add({.name = u"One"_s, .picture = picture});
        Playlists::Playlist other = lists().playlist(id).value();
        other.picture = lists().keepPicture(wide);
        lists().change(other);
        QVERIFY(!QFile::exists(picture.toLocalFile()));
        lists().remove(id);
        QVERIFY(!QFile::exists(other.picture.toLocalFile()));
        QVERIFY(lists().all().isEmpty());
        QVERIFY(lists().keepPicture({}).isEmpty());
    }

    void aPictureFromElsewhereIsNeverRemoved()
    {
        const QString file = m_dir->filePath(u"holiday.png"_s);
        QImage image(20, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(file));
        lists().remove(lists().add({.name = u"One"_s, .picture = QUrl::fromLocalFile(file)}));
        QVERIFY(QFile::exists(file));
    }

    void linksToPlaylists_data()
    {
        QTest::addColumn<QString>("link");
        QTest::addColumn<QString>("page");
        QTest::newRow("music") << u"https://music.youtube.com/playlist?list=PLr9_x-1"_s << u"VLPLr9_x-1"_s;
        QTest::newRow("video") << u" https://www.youtube.com/watch?v=abc&list=PLr9&index=2 "_s << u"VLPLr9"_s;
        QTest::newRow("no scheme") << u"youtube.com/playlist?list=OLAK5uy_a"_s << u"VLOLAK5uy_a"_s;
        QTest::newRow("short") << u"https://youtu.be/abc?list=PLr9"_s << u"VLPLr9"_s;
        QTest::newRow("elsewhere") << u"https://example.com/playlist?list=PLr9"_s << QString();
        QTest::newRow("lookalike") << u"https://youtube.com.example.com/?list=PLr9"_s << QString();
        QTest::newRow("song") << u"https://www.youtube.com/watch?v=abc"_s << QString();
        QTest::newRow("radio") << u"https://www.youtube.com/watch?v=abc&list=RDabc"_s << QString();
        QTest::newRow("private") << u"https://music.youtube.com/playlist?list=LM"_s << QString();
        QTest::newRow("strange") << u"https://youtube.com/playlist?list=a%2F..%2Fb"_s << QString();
        QTest::newRow("words") << u"road to goa"_s << QString();
    }
    void linksToPlaylists()
    {
        QFETCH(QString, link);
        QTEST(playlistPageOf(link), "page");
    }

    void tablesOfSongs_data()
    {
        QTest::addColumn<QByteArray>("table");
        QTest::addColumn<QList<NamedSong>>("songs");
        const QList<NamedSong> two{
            {.title = u"Lantern \"Season\", Live"_s, .artist = u"Mira Vale"_s, .length = 238s},
            {.title = u"बारिश"_s, .artist = u"Kavi, Noor"_s, .length = 0s}};
        QTest::newRow("exporter")
            << QByteArray("\xEF\xBB\xBF\"Track URI\",\"Track Name\",\"Artist Name(s)\","
                          "\"Track Duration (ms)\"\r\n\"x\",\"Lantern \"\"Season\"\", Live\","
                          "\"Mira Vale\",\"238400\"\r\n\"y\",\"बारिश\",\"Kavi, Noor\",\"\"\r\n")
            << two;
        QTest::newRow("semicolons") << QByteArray("title;artist\nPaper Suns;Ostrava Kids\n;nobody\n")
                                    << QList<NamedSong>{
                                           {.title = u"Paper Suns"_s, .artist = u"Ostrava Kids"_s}};
        QTest::newRow("no artist") << QByteArray("Title\nPaper Suns")
                                   << QList<NamedSong>{{.title = u"Paper Suns"_s}};
        QTest::newRow("no titles") << QByteArray("a,b\nc,d\n") << QList<NamedSong>{};
        QTest::newRow("not a table") << QByteArray("%PDF-1.7\n\0\1\2", 12) << QList<NamedSong>{};
        QTest::newRow("empty") << QByteArray() << QList<NamedSong>{};
    }
    void tablesOfSongs()
    {
        QFETCH(QByteArray, table);
        QTEST(olivia::core::songsInTable(table), "songs");
    }

    void theSameSongIsFoundAndNoOther()
    {
        const QList<Song> found{song(u"cover"_s, u"Fernlight"_s, u"Someone Else"_s),
                                song(u"live"_s, u"Fernlight (Live)"_s, u"Oda Lind"_s),
                                song(u"right"_s, u"Fernlight"_s, u"Oda Lind"_s),
                                song(u"other"_s, u"Stillwater"_s, u"Oda Lind"_s)};
        const auto best = [&found](const NamedSong& wanted) {
            const std::optional<Song> song = bestFor(wanted, found);
            return song ? song->id : QString();
        };
        QCOMPARE(best({.title = u"FERNLIGHT"_s, .artist = u"Oda Lind, Guest"_s}), u"right"_s);
        QCOMPARE(best({.title = u"Fernlight - Remastered 2011"_s, .artist = u"Oda Lind"_s}), u"right"_s);
        QCOMPARE(best({.title = u"Fernlight (Live)"_s, .artist = u"Oda Lind"_s}), u"live"_s);
        QCOMPARE(best({.title = u"Fernlight"_s, .artist = u"Kavi"_s}), QString());
        QCOMPARE(best({.title = u"Hidden track"_s, .artist = u"Oda Lind"_s}), QString());
    }

    void aLongPageIsReadToItsEnd()
    {
        FakeCatalogue catalogue;
        const auto page = [](const QList<Song>& songs, const QString& next) {
            PageAnswer answer;
            answer.page.about.title = u"Road to Goa"_s;
            answer.page.shelves = {{.songs = songs}};
            answer.page.next = next;
            return answer;
        };
        catalogue.pages[u"VL1"_s] = page({song(u"a"_s), song(u"b"_s)}, u"n1"_s);
        catalogue.pages[u"n1"_s] = page({song(u"b"_s), song(u"c"_s)}, {});
        PlaylistImport import(catalogue);
        QSignalSpy finished(&import, &PlaylistImport::finished);
        import.readPage(u"VL1"_s);
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(import.name(), u"Road to Goa"_s);
        const QStringList all{u"a"_s, u"b"_s, u"c"_s};
        QCOMPARE(ids(import.songs()), all);
        import.readPage(u"gone"_s);
        QTRY_COMPARE(finished.size(), 2);
        QCOMPARE(import.error(), CatalogueError::Offline);
        QVERIFY(import.songs().isEmpty());
    }

    void songsAreLookedUpByTheirNames()
    {
        FakeCatalogue catalogue;
        catalogue.found.songs = {song(u"a"_s, u"Paper Suns"_s), song(u"b"_s, u"Kite Weather"_s)};
        PlaylistImport import(catalogue);
        QSignalSpy finished(&import, &PlaylistImport::finished);
        import.lookUp({{.title = u"Kite Weather"_s, .artist = u"Mira Vale"_s},
                       {.title = u"Demo 4"_s, .artist = u"Station Four"_s},
                       {.title = u"Paper Suns"_s, .artist = u"Mira Vale"_s},
                       {.title = u"Kite Weather"_s, .artist = u"Mira Vale"_s}});
        QTRY_COMPARE(finished.size(), 1);
        const QStringList inOrder{u"b"_s, u"a"_s};
        QCOMPARE(ids(import.songs()), inOrder);
        QCOMPARE(import.missing().size(), 1);
        QCOMPARE(import.missing().first().title, u"Demo 4"_s);
        QCOMPARE(import.done(), 4);
        QCOMPARE(catalogue.searched.size(), 4);
    }

    void lookingUpStopsWithoutInternet()
    {
        FakeCatalogue catalogue;
        catalogue.found.error = CatalogueError::Offline;
        PlaylistImport import(catalogue);
        QSignalSpy finished(&import, &PlaylistImport::finished);
        import.lookUp(QList<NamedSong>(40, {.title = u"Kite Weather"_s}));
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(import.error(), CatalogueError::Offline);
        QVERIFY(catalogue.searched.size() <= 3);
        import.stop();
        QCOMPARE(import.total(), 0);
        QCOMPARE(import.error(), CatalogueError::None);
    }

private:
    void open()
    {
        m_library.reset();
        m_library = std::make_unique<Library>(m_dir->filePath(u"library.db"_s));
    }
    Playlists& lists() { return m_library->playlists(); }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Library> m_library;
};

QTEST_GUILESS_MAIN(PlaylistsTest)
#include "tst_playlists.moc"
