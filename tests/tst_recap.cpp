#include "core/music/recap.h"
#include "core/settings/settings.h"
#include "fake_sounds.h"
#include "services/library/backup.h"
#include "services/library/library.h"
#include "services/offline/offline_songs.h"

#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia;
using core::Heard;
using core::Song;
using services::Backup;

namespace {

Song song(const QString& id, const QString& artist = u"Mira Vale"_s)
{
    Song song;
    song.id = id;
    song.title = u"Song "_s + id;
    song.artists = {{.name = artist, .id = {}}};
    song.cover = QUrl(u"https://example.com/"_s + id);
    return song;
}

QDateTime at(int month, int day, int hour = 12)
{
    return {QDate(2026, month, day), QTime(hour, 0)};
}

/// All that one listener has.
struct Olivia
{
    explicit Olivia(const QString& folder)
        : settings(folder + u"/olivia.conf"_s)
        , library(folder + u"/library.db"_s)
        , offline(
              library.store(), sounds, [](const QString&) {}, folder + u"/offline"_s)
        , backup(library, settings, offline)
    {}
    FakeSounds sounds;
    core::Settings settings;
    services::Library library;
    services::OfflineSongs offline;
    Backup backup;
};

} // namespace

class RecapTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aMonthIsToldByItsDays()
    {
        // The 4th and the 11th of October 2026 are Sundays, the 5th is a Monday.
        const QList<Heard> heard{{u"a"_s, at(10, 4), 3min},
                                 {u"a"_s, at(10, 11), 3min},
                                 {u"b"_s, at(10, 5), 4min},
                                 {u"c"_s, at(10, 5), 1min},
                                 {u"gone"_s, at(10, 5), 9min}};
        const core::Recap recap =
            core::recapOf(heard, {song(u"a"_s), song(u"b"_s, u"Tom Arden"_s), song(u"c"_s, u"mira vale"_s)},
                          core::Span::Month);
        QCOMPARE(recap.length, 11min);
        QCOMPARE(recap.songs, 3);
        QCOMPARE(recap.artists, 2);
        QCOMPARE(recap.parts.size(), 7);
        QCOMPARE(recap.most, 6);
        QCOMPARE(recap.topSongs.first().song.id, u"a"_s);
        QCOMPARE(recap.topSongs.first().times, 2);
        QCOMPARE(recap.topSongs.at(1).song.id, u"b"_s);
        QCOMPARE(recap.topArtists.first().length, 7min);
        QCOMPARE(recap.topArtists.first().picture, song(u"a"_s).cover);
        const core::Recap year = core::recapOf(heard, {song(u"a"_s)}, core::Span::Year);
        QCOMPARE(year.parts.size(), 12);
        QCOMPARE(year.most, 9);
        QCOMPARE(core::recapOf({}, {}, core::Span::Year).most, -1);
    }

    void theLibraryKnowsItsMonths()
    {
        services::Library library(u":memory:"_s);
        QVERIFY(library.monthsHeard().isEmpty());
        library.addPlay(song(u"a"_s), 3min, at(9, 30, 23));
        library.addPlay(song(u"a"_s), 3min, at(10, 1, 0));
        library.addPlay(song(u"b"_s), 3min, at(10, 31, 23));
        QCOMPARE(library.monthsHeard(), (QList<QDate>{QDate(2026, 10, 1), QDate(2026, 9, 1)}));
        QCOMPARE(library.heard(at(10, 1, 0), at(11, 1, 0)).size(), 2);
        QCOMPARE(library.songsHeard(at(9, 1, 0), at(10, 1, 0)).size(), 1);
        QCOMPARE(library.songsHeardCount(), 2);
    }

    void aBackupBringsEverythingToAnEmptyOlivia()
    {
        const QTemporaryDir one;
        const QTemporaryDir other;
        const QString file = one.filePath(Backup::fileName());
        Olivia from(one.path());
        fill(from);
        QCOMPARE(from.backup.save(file), QString());

        Olivia to(other.path());
        QSignalSpy theme(&to.settings, &core::Settings::themeChanged);
        const Backup::Added added = to.backup.restore(file);
        QCOMPARE(added.problem, QString());
        QCOMPARE(added.liked, 2);
        QCOMPARE(added.playlists, 1);
        QCOMPARE(added.plays, 2);
        QCOMPARE(to.library.liked(), from.library.liked());
        QVERIFY(to.library.isNotForMe(u"c"_s));
        QVERIFY(to.library.isPageLiked(u"album"_s));
        const services::Playlists::Playlist list = to.library.playlists().all().first();
        QCOMPARE(list.name, u"Late trains"_s);
        QVERIFY(list.pinned && list.picture.isLocalFile());
        QCOMPARE(to.library.playlists().folders().first().name, u"Work"_s);
        QCOMPARE(to.library.playlists().songs(list.id).size(), 2);
        QCOMPARE(to.offline.state(u"b"_s), services::OfflineSongs::State::Waiting);
        QCOMPARE(to.settings.theme(), core::Settings::Theme::Black);
        QCOMPARE(to.settings.pastSearches(), QStringList{u"lantern"_s});
        QCOMPARE(theme.size(), 1);

        // Once more brings nothing, and takes nothing away.
        to.library.setLiked(song(u"new"_s), true);
        const Backup::Added again = to.backup.restore(file);
        QVERIFY(!again.anything && again.problem.isEmpty());
        QCOMPARE(to.library.liked().size(), 3);
        QCOMPARE(to.library.playlists().all().size(), 1);
    }

    void whatIsNoBackupIsRefused()
    {
        const QTemporaryDir dir;
        Olivia olivia(dir.path());
        const auto refused = [&](const QByteArray& content) {
            QFile file(dir.filePath(u"file"_s));
            return file.open(QIODevice::WriteOnly) && file.write(content) >= 0 && file.flush() &&
                   !olivia.backup.restore(file.fileName()).problem.isEmpty();
        };
        QVERIFY(refused("music"));
        QVERIFY(refused("{}"));
        QVERIFY(refused(R"({"oliviaBackup": 99})"));
        QVERIFY(!olivia.backup.restore(dir.filePath(u"none"_s)).problem.isEmpty());
        QVERIFY(!olivia.backup.save(dir.filePath(u"no/such/folder"_s)).isEmpty());
        // Damaged rows are left out.
        QVERIFY(!refused(R"({"oliviaBackup": 1, "songs": [1, ["a"], []], "likes": [["a", 1], [null, 2]],
                             "plays": [["a", 1, 1]], "playlists": [3, {}], "offline": ["x", []]})"));
        QVERIFY(olivia.library.liked().isEmpty());
    }

private:
    static void fill(Olivia& olivia)
    {
        olivia.library.setLiked(song(u"a"_s), true);
        olivia.library.setLiked(song(u"b"_s), true);
        olivia.library.setNotForMe(song(u"c"_s));
        olivia.library.setLiked({.kind = core::Kind::Album, .id = u"album"_s, .title = u"Low Tide"_s}, true);
        olivia.library.addPlay(song(u"a"_s), 3min, at(10, 1));
        olivia.library.addPlay(song(u"d"_s), 3min, at(10, 2));
        services::Playlists& lists = olivia.library.playlists();
        QImage picture(8, 8, QImage::Format_RGB32);
        picture.fill(Qt::blue);
        lists.add({.name = u"Late trains"_s,
                   .folder = lists.addFolder(u"Work"_s),
                   .pinned = true,
                   .picture = lists.keepPicture(picture)},
                  {song(u"a"_s), song(u"b"_s)});
        olivia.offline.keep({song(u"b"_s)}, u"One"_s);
        olivia.settings.setTheme(core::Settings::Theme::Black);
        olivia.settings.addPastSearch(u"lantern"_s);
    }
};

QTEST_GUILESS_MAIN(RecapTest)
#include "tst_recap.moc"
