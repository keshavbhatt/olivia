#include "fake_catalogue.h"
#include "music_files.h"
#include "services/covers/covers.h"
#include "services/files/own_files.h"
#include "services/files/own_sounds.h"
#include "services/files/tags.h"
#include "services/library/library.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "services/player/player.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace olivia;
using services::Library;
using services::OwnFiles;

namespace {

QStringList titles(const QList<core::Song>& songs)
{
    QStringList titles;
    for (const core::Song& song : songs) {
        titles.append(song.title);
    }
    return titles;
}

QStringList titles(const QList<core::Card>& cards)
{
    QStringList titles;
    for (const core::Card& card : cards) {
        titles.append(card.title);
    }
    return titles;
}

} // namespace

class FilesTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_music = m_dir->filePath(u"Music"_s);
        QVERIFY(writeMusic(m_music + u"/Late Hours/01 one.wav"_s, {.title = u"Fernlight"_s,
                                                                   .artist = u"Mira Vale"_s,
                                                                   .album = u"Late Hours"_s,
                                                                   .track = 1,
                                                                   .cover = Qt::red}));
        QVERIFY(writeMusic(m_music + u"/Late Hours/02 two.wav"_s, {.title = u"The Slow Room"_s,
                                                                   .artist = u"Mira Vale"_s,
                                                                   .album = u"Late Hours"_s,
                                                                   .track = 2,
                                                                   .cover = Qt::red}));
        QVERIFY(writeMusic(m_music + u"/Mixed/07 - Lolo Fey - Sugar_Static.wav"_s, {}));
        QFile broken(m_music + u"/broken.mp3"_s);
        QVERIFY(broken.open(QIODevice::WriteOnly) && broken.write("nothing") > 0);
        openLibrary();
    }

    void cleanup()
    {
        m_files.reset();
        m_library.reset();
    }

    void namesAreReadFromTheFileOrItsName()
    {
        const auto tags = services::readTags(m_music + u"/Late Hours/01 one.wav"_s);
        QVERIFY(tags.has_value());
        QCOMPARE(tags->title, u"Fernlight"_s);
        QCOMPARE(tags->artists, QStringList{u"Mira Vale"_s});
        QCOMPARE(tags->track, 1);
        QCOMPARE(tags->length.count(), 1);
        QVERIFY(!tags->picture.isEmpty());
        const auto bare = services::readTags(m_music + u"/Mixed/07 - Lolo Fey - Sugar_Static.wav"_s);
        QCOMPARE(bare->title, u"Sugar Static"_s);
        QCOMPARE(bare->artists, QStringList{u"Lolo Fey"_s});
        QCOMPARE(bare->track, 7);
        QVERIFY(!services::readTags(m_music + u"/broken.mp3"_s));
        QVERIFY(!services::readTags(m_music + u"/none.wav"_s));
    }

    void aFolderIsReadAndSorted()
    {
        read();
        QCOMPARE(titles(m_files->songs()),
                 (QStringList{u"Fernlight"_s, u"Sugar Static"_s, u"The Slow Room"_s}));
        QCOMPARE(m_files->folders().first().songs, 3);
        QCOMPARE(m_files->folders().first().name(), u"Music"_s);
        const QList<core::Card> albums = m_files->albums();
        QCOMPARE(titles(albums), QStringList{u"Late Hours"_s});
        QCOMPARE(titles(albums.first().songs), (QStringList{u"Fernlight"_s, u"The Slow Room"_s}));
        QCOMPARE(albums.first().line, u"Mira Vale"_s);
        QVERIFY(QImage(albums.first().picture.toLocalFile()).pixelColor(5, 5).red() > 200);
        QCOMPARE(QDir(m_dir->filePath(u"covers"_s)).entryList(QDir::Files).size(), 1);
        QCOMPARE(titles(m_files->artists()), (QStringList{u"Lolo Fey"_s, u"Mira Vale"_s}));
        QCOMPARE(titles(m_files->subfolders()), (QStringList{u"Late Hours"_s, u"Mixed"_s}));
        QCOMPARE(titles(m_files->find(u"mira slow"_s)), QStringList{u"The Slow Room"_s});
        QVERIFY(m_files->find(u" "_s).isEmpty());
        QVERIFY(!m_files->addFolder(m_music));
        QVERIFY(!m_files->addFolder(m_music + u"/Mixed"_s));
    }

    void itIsThereAtTheNextStartWithoutReadingAgain()
    {
        read();
        const QString id = m_files->songs().first().id;
        m_files.reset();
        m_library.reset();
        openLibrary();
        QCOMPARE(m_files->songs().first().id, id);
        QCOMPARE(m_files->songs().size(), 3);
        look();
        QCOMPARE(m_files->total(), 1); // only the broken one is tried again
    }

    void changesAreFound()
    {
        read();
        const core::Song first = m_files->songs().first();
        m_library->setLiked(first, true);
        // Moved, lost, new and written again.
        QVERIFY(QFile::rename(m_music + u"/Late Hours/01 one.wav"_s, m_music + u"/01 one.wav"_s));
        QVERIFY(QFile::remove(m_music + u"/Late Hours/02 two.wav"_s));
        QVERIFY(writeMusic(m_music + u"/new.wav"_s, {.title = u"Kite Weather"_s}));
        look();
        QCOMPARE(titles(m_files->songs()),
                 (QStringList{u"Fernlight"_s, u"Kite Weather"_s, u"Sugar Static"_s}));
        QCOMPARE(m_files->songs().first().id, first.id);
        QCOMPARE(m_files->pathOf(first.id), m_music + u"/01 one.wav"_s);
        QVERIFY(writeMusic(m_music + u"/new.wav"_s, {.title = u"Kite Weather II"_s}, 2));
        look();
        QCOMPARE(m_files->songs().at(1).title, u"Kite Weather II"_s);
        QCOMPARE(m_files->songs().at(1).length.count(), 2);
    }

    void aWatchedFolderIsLookedAtByItself()
    {
        m_files->setWatching(true);
        read();
        QVERIFY(writeMusic(m_music + u"/Mixed/new.wav"_s, {.title = u"Kite Weather"_s}));
        QTRY_COMPARE_WITH_TIMEOUT(m_files->songs().size(), 4, 8000);
    }

    void aDriveThatIsAwayKeepsItsSongs()
    {
        read();
        const QString id = m_files->songs().first().id;
        QVERIFY(QDir().rename(m_music, m_dir->filePath(u"away"_s)));
        look();
        QVERIFY(!m_files->folders().first().there);
        QCOMPARE(m_files->folders().first().songs, 3);
        QVERIFY(m_files->songs().isEmpty());
        // Where the drive was, an empty folder stays.
        QVERIFY(QDir().mkpath(m_music));
        look();
        QVERIFY(!m_files->folders().first().there);
        QVERIFY(QDir().rmdir(m_music));
        QVERIFY(QDir().rename(m_dir->filePath(u"away"_s), m_music));
        look();
        QVERIFY(m_files->folders().first().there);
        QCOMPARE(m_files->songs().first().id, id);
    }

    void aFolderTakenAwayComesBackWithItsSongs()
    {
        read();
        const core::Song song = m_files->songs().first();
        m_files->removeFolder(m_files->folders().first().id);
        QVERIFY(m_files->folders().isEmpty() && m_files->songs().isEmpty());
        QVERIFY(!m_files->pathOf(song.id).isEmpty());
        QVERIFY(QFile::exists(m_files->pathOf(song.id)));
        read();
        QCOMPARE(m_files->songs().first(), song);
        // A folder around it takes its place.
        QVERIFY(m_files->addFolder(m_dir->path()));
        QTRY_VERIFY(!m_files->isReading());
        QCOMPARE(m_files->folders().size(), 1);
        QCOMPARE(m_files->songs().size(), 3);
        QCOMPARE(m_files->songs().first().id, song.id);
    }

    void filesFromAnywhereAreOpened()
    {
        QSignalSpy opened(m_files.get(), &OwnFiles::opened);
        m_files->open({m_music + u"/Mixed/07 - Lolo Fey - Sugar_Static.wav"_s, m_music + u"/Late Hours"_s,
                       m_music + u"/broken.mp3"_s});
        QVERIFY(opened.wait());
        QCOMPARE(titles(opened.first().first().value<QList<core::Song>>()),
                 (QStringList{u"Sugar Static"_s, u"Fernlight"_s, u"The Slow Room"_s}));
        QCOMPARE(opened.first().last().toStringList(), QStringList{m_music + u"/broken.mp3"_s});
        // They are played, not kept among the listener's files.
        QVERIFY(m_files->songs().isEmpty());
        read();
        QCOMPARE(m_files->songs().size(), 3);
    }

    void aFileIsPlayedAndGoesOnWithOthers()
    {
        read();
        FakeSounds others;
        services::OfflineSongs offline(
            m_library->store(), others, [](const QString&) {}, m_dir->filePath(u"offline"_s));
        services::OwnSounds sounds(*m_files, offline, others);
        FakeCatalogue catalogue;
        services::Player player(sounds, "null");
        services::Playback playback(player, catalogue, [](const QStringList&) {});
        playback.setTaste({.files = [this] { return m_files->songs(); }});
        const core::Song song = m_files->songs().first();
        playback.play(song);
        if (!player.isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        QTRY_COMPARE(player.state(), services::Player::State::Playing);
        QVERIFY(others.looked.isEmpty());
        // The catalogue knows no such song: the other files follow.
        QTRY_COMPARE(playback.queue().coming().size(), 2);
        QTRY_COMPARE(player.song().title, playback.queue().current()->title);
        QTRY_VERIFY(player.song().id != song.id);
    }

    void songsLikeAFileAreFoundByItsName()
    {
        read();
        FakeSounds others;
        services::OfflineSongs offline(
            m_library->store(), others, [](const QString&) {}, m_dir->filePath(u"offline"_s));
        services::OwnSounds sounds(*m_files, offline, others);
        FakeCatalogue catalogue;
        core::Song same = m_files->songs().first();
        same.id = u"known"_s;
        catalogue.found.songs = {same};
        core::Song like = same;
        like.id = u"like"_s;
        like.title = u"Night Bus"_s;
        services::Player player(sounds, "null");
        services::Playback playback(player, catalogue, [](const QStringList&) {});
        playback.play(m_files->songs().first());
        QTRY_COMPARE(catalogue.asked, QStringList{u"known"_s});
        catalogue.answer(0, {.songs = {like}});
        QTRY_COMPARE(playback.queue().coming().size(), 1);
        QCOMPARE(playback.queue().coming().first().id, u"like"_s);
    }

    void aFileThatIsNotThereSaysSo()
    {
        read();
        FakeSounds others;
        services::OfflineSongs offline(
            m_library->store(), others, [](const QString&) {}, m_dir->filePath(u"offline"_s));
        services::OwnSounds sounds(*m_files, offline, others);
        QSignalSpy failed(&sounds, &services::SoundSource::failed);
        const QString id = m_files->songs().first().id;
        QVERIFY(QFile::remove(m_files->pathOf(id)));
        sounds.find(id);
        QCOMPARE(failed.size(), 1);
        QCOMPARE(failed.first().last().value<services::SoundError>(), services::SoundError::NotThere);
    }

    void largeCoversAreReadAtTheSizeTheyAreShown()
    {
        QImage scan(3000, 3000, QImage::Format_RGB32);
        scan.fill(Qt::blue);
        const QString path = m_dir->filePath(u"cover.jpg"_s);
        QVERIFY(scan.save(path));
        services::Covers covers(m_dir->filePath(u"net"_s));
        QSize size;
        covers.ask(QUrl::fromLocalFile(path), 200, this,
                   [&size](const QImage& image) { size = image.size(); });
        QTRY_COMPARE(size, QSize(240, 240));
        covers.ask(QUrl::fromLocalFile(path), 500, this,
                   [&size](const QImage& image) { size = image.size(); });
        QTRY_COMPARE(size, QSize(544, 544));
    }

private:
    void openLibrary()
    {
        m_library = std::make_unique<Library>(m_dir->filePath(u"library.db"_s));
        QVERIFY(m_library->isKept());
        m_files = std::make_unique<OwnFiles>(m_library->store(), m_dir->filePath(u"covers"_s));
    }
    void read()
    {
        QVERIFY(m_files->addFolder(m_music));
        QTRY_VERIFY(!m_files->isReading());
    }
    void look()
    {
        m_files->look();
        QTRY_VERIFY(!m_files->isReading());
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_music;
    std::unique_ptr<Library> m_library;
    std::unique_ptr<OwnFiles> m_files;
};

QTEST_GUILESS_MAIN(FilesTest)
#include "tst_files.moc"
