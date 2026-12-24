#include "core/settings/settings.h"
#include "fake_catalogue.h"
#include "fake_server.h"
#include "music_files.h"
#include "other_parts.h"
#include "services/covers/covers.h"
#include "services/files/own_files.h"
#include "services/library/library.h"
#include "services/lyrics/song_lyrics.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/choices.h"
#include "tk/ui/fields.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/testing.h"
#include "tk/ui/text.h"
#include "ui/look.h"
#include "ui/pages/files_page.h"
#include "ui/pages/own_page.h"
#include "ui/pages/playlists_page.h"
#include "ui/pages/recap_page.h"
#include "ui/parts/backup_sheet.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/grip.h"
#include "ui/parts/import_sheet.h"
#include "ui/parts/music_folders.h"
#include "ui/parts/places.h"
#include "ui/parts/playlist_sheets.h"
#include "ui/parts/reach.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_list.h"
#include "ui/parts/song_row.h"
#include "ui/shell/main_window.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QNetworkAccessManager>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia;
using olivia::core::Song;
using services::Playlists;

namespace {

Song song(const QString& id)
{
    Song song;
    song.id = id;
    song.title = u"Song "_s + id;
    song.artists = {{u"Mira Vale"_s, {}}};
    song.length = 200s;
    return song;
}

QList<Song> songs(const QString& idsInOne)
{
    QList<Song> list;
    for (const QChar id : idsInOne) {
        list.append(song(QString(id)));
    }
    return list;
}

QString ids(const QList<Song>& songs)
{
    QString ids;
    for (const Song& one : songs) {
        ids += one.id;
    }
    return ids;
}

} // namespace

/// The listener's own playlists, by the window's own controls.
class OwnPlaylistsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QGuiApplication::setApplicationDisplayName(u"Olivia"_s);
    }

    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_settings = std::make_unique<core::Settings>(m_dir->filePath(u"olivia.conf"_s));
        m_look = std::make_unique<ui::Look>(*qApp, *m_settings);
        tk::ui::setAnimationsOff(true);
        m_catalogue = std::make_unique<FakeCatalogue>();
        m_sounds = std::make_unique<FakeSounds>();
        m_player = std::make_unique<services::Player>(*m_sounds, "null");
        m_playback = std::make_unique<services::Playback>(*m_player, *m_catalogue, [](const QStringList&) {});
        m_covers = std::make_unique<services::Covers>(m_dir->filePath(u"covers"_s));
        m_library = std::make_unique<services::Library>(m_dir->filePath(u"library.db"_s));
        m_files = std::make_unique<services::OwnFiles>(m_library->store(), m_dir->filePath(u"own"_s));
        m_offline = std::make_unique<services::OfflineSongs>(
            m_library->store(), *m_sounds, [](const QString&) {}, m_dir->filePath(u"offline"_s));
        m_lyricsService =
            std::make_unique<services::LyricsService>(m_network, QUrl(u"http://127.0.0.1:1/"_s));
        m_lyrics = std::make_unique<services::SongLyrics>(m_library->store(), *m_lyricsService);
        m_window = std::make_unique<ui::MainWindow>(
            ui::Music{*m_settings, *m_catalogue, *m_covers, *m_library, *m_files, *m_offline, m_connection,
                      *m_lyrics, *m_playback, m_others.engine, m_others.heard, m_others.proxies,
                      m_others.supporter, m_places},
            *m_look);
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
        m_window->openPlace(ui::MainWindow::Playlists);
    }

    void cleanup()
    {
        m_window.reset();
        m_playback.reset();
        m_player.reset();
        m_offline.reset();
        m_files.reset();
        m_library.reset();
    }

    void aPlaylistIsMadeAndFilled()
    {
        m_catalogue->charts.songs = songs(u"abcdef"_s);
        noFaults();
        press(u"New playlist"_s);
        auto* sheet = find<ui::PlaylistSheet>();
        QVERIFY(!sheet->primaryButton()->isEnabled());
        noFaults();
        find<QLineEdit>(u"playlistName"_s)->setText(u" Late trains "_s);
        sheet->primaryButton()->click();
        auto* page = find<ui::OwnPage>();
        QVERIFY(page != nullptr);
        QCOMPARE(lists().all().first().name, u"Late trains"_s);
        QTRY_VERIFY(shown(u"Add"_s) != nullptr);
        noFaults();
        press(u"Add"_s);
        QTRY_COMPARE(ids(lists().songs(page->id())), u"a"_s);
        QTRY_VERIFY(m_window->findChild<QPushButton*>(u"playOwn"_s)->isVisible());
        noFaults();
    }

    void songsMoveByTheirHandleAndByKeys()
    {
        const qint64 id = lists().add({.name = u"One"_s}, songs(u"abcd"_s));
        open(id);
        auto* list = find<ui::OwnPage>()->findChild<ui::SongList*>();
        QTRY_COMPARE(list->findChildren<ui::Grip*>().size(), 4);
        const auto grip = [list](const QString& title) -> ui::Grip* {
            for (auto* row : list->findChildren<ui::SongRow*>()) {
                if (!row->isHidden() && row->song().title == title) {
                    return row->findChild<ui::Grip*>();
                }
            }
            return nullptr;
        };
        ui::Grip* first = grip(u"Song a"_s);
        const int row = first->parentWidget()->height();
        QTest::mousePress(first, Qt::LeftButton);
        QTest::mouseMove(list, {40, (row * 3) - 4});
        QTest::mouseRelease(list, Qt::LeftButton, {}, {40, (row * 3) - 4});
        QCOMPARE(ids(lists().songs(id)), u"bcad"_s);
        // Let go where it began, or given up: nothing moves.
        QTest::mousePress(grip(u"Song b"_s), Qt::LeftButton);
        QTest::mouseRelease(list, Qt::LeftButton, {}, {40, 10});
        QTest::mousePress(grip(u"Song b"_s), Qt::LeftButton);
        QTest::mouseMove(list, {40, row * 4});
        QTest::keyClick(list, Qt::Key_Escape);
        QTest::mouseRelease(list, Qt::LeftButton, {}, {40, row * 4});
        QCOMPARE(ids(lists().songs(id)), u"bcad"_s);
        QCOMPARE(QWidget::mouseGrabber(), nullptr);

        QTest::keyClick(grip(u"Song b"_s), Qt::Key_Down);
        QCOMPARE(ids(lists().songs(id)), u"cbad"_s);
        auto* held = qobject_cast<ui::Grip*>(m_window->focusWidget());
        QVERIFY(held != nullptr);
        QTest::keyClick(held, Qt::Key_Down);
        QCOMPARE(ids(lists().songs(id)), u"cabd"_s);
    }

    void aSongGoesOutAndComesBack()
    {
        const qint64 id = lists().add({.name = u"One"_s}, songs(u"abc"_s));
        open(id);
        auto* list = find<ui::OwnPage>()->findChild<ui::SongList*>();
        Q_EMIT list->removeAsked(1);
        QCOMPARE(ids(lists().songs(id)), u"ac"_s);
        find<tk::ui::Toast>()->actionButton()->click();
        QCOMPARE(ids(lists().songs(id)), u"abc"_s);
    }

    void aSongIsAddedToAPlaylist()
    {
        lists().add({.name = u"Quiet water"_s}, songs(u"a"_s));
        const qint64 other = lists().add({.name = u"Running"_s});
        ui::openAddToPlaylist(music(), {song(u"a"_s)}, m_window.get());
        auto* sheet = find<ui::AddToSheet>();
        const QList<tk::ui::ListRow*> rows = sheet->findChildren<tk::ui::ListRow*>();
        QCOMPARE(rows.size(), 2);
        const QList<QLabel*> words = rows.last()->findChildren<QLabel*>();
        QVERIFY(
            std::ranges::any_of(words, [](const QLabel* one) { return one->text() == u"Already in it"_s; }));
        noFaults();
        auto* field = sheet->findChild<QLineEdit*>();
        field->setText(u"run"_s);
        QVERIFY(rows.first()->isVisible() && !rows.last()->isVisible());
        field->setText(u"nothing"_s);
        noFaults();
        field->clear();
        Q_EMIT rows.first()->clicked();
        QCOMPARE(ids(lists().songs(other)), u"a"_s);
        find<tk::ui::Toast>()->actionButton()->click();
        QVERIFY(lists().songs(other).isEmpty());
    }

    void withoutAPlaylistANewOneIsOffered()
    {
        ui::openAddToPlaylist(music(), songs(u"ab"_s), m_window.get());
        find<QLineEdit>(u"playlistName"_s)->setText(u"One"_s);
        find<ui::PlaylistSheet>()->primaryButton()->click();
        QCOMPARE(ids(lists().songs(lists().all().first().id)), u"ab"_s);
        // It stays where the listener was, and says where the songs went.
        QCOMPARE(find<ui::OwnPage>(), nullptr);
        find<tk::ui::Toast>()->actionButton()->click();
        QVERIFY(find<ui::OwnPage>() != nullptr);
    }

    void foldersAreMadeWhereTheyAreNeeded()
    {
        const qint64 id = lists().add({.name = u"One"_s}, songs(u"a"_s));
        open(id);
        m_window->findChild<QToolButton*>(u"editPlaylist"_s)->click();
        auto* sheet = find<ui::PlaylistSheet>();
        auto* folders = find<QComboBox>(u"playlistFolder"_s);
        folders->setCurrentIndex(folders->count() - 1);
        Q_EMIT folders->activated(folders->currentIndex());
        QVERIFY(!sheet->primaryButton()->isEnabled());
        noFaults();
        sheet->findChildren<QLineEdit*>().last()->setText(u"Work"_s);
        sheet->primaryButton()->click();
        QCOMPARE(lists().folders().first().name, u"Work"_s);
        QCOMPARE(lists().playlist(id)->folder, lists().folders().first().id);
        m_window->goBack();
        noFaults();
        m_window->openPage({.kind = core::Kind::Folder, .id = QString::number(lists().folders().first().id)});
        QCOMPARE(find<ui::FolderPage>()->findChildren<ui::CardTile*>().size(), 1);
        noFaults();
        lists().removeFolder(lists().folders().first().id);
        QTRY_COMPARE(find<ui::FolderPage>(), nullptr);
        QCOMPARE(m_window->place(), static_cast<int>(ui::MainWindow::Playlists));
    }

    void aDeletedPlaylistLeavesNoPageBehind()
    {
        const qint64 id = lists().add({.name = u"One"_s}, songs(u"a"_s));
        const qint64 other = lists().add({.name = u"Two"_s}, songs(u"b"_s));
        open(id);
        open(other);
        lists().remove(id);
        QTRY_COMPARE(m_window->findChildren<ui::OwnPage*>().size(), 1);
        QVERIFY(find<ui::OwnPage>()->isVisible());
        m_window->goBack();
        QCOMPARE(m_window->place(), static_cast<int>(ui::MainWindow::Playlists));
    }

    void aPlaylistComesFromALink()
    {
        services::PageAnswer answer;
        answer.page.about.title = u"Road to Goa"_s;
        answer.page.shelves = {{.songs = songs(u"abc"_s)}};
        m_catalogue->pages[u"VLPL1"_s] = answer;
        press(u"Import"_s);
        auto* sheet = find<ui::ImportSheet>();
        QPushButton* start = sheet->primaryButton();
        QVERIFY(!start->isEnabled());
        noFaults();
        auto* link = find<QLineEdit>(u"importLink"_s);
        link->setText(u"https://example.com/list"_s);
        QTRY_VERIFY(sheet->findChild<tk::ui::Field*>()->hasError());
        QVERIFY(!start->isEnabled());
        noFaults();
        link->setText(u"https://music.youtube.com/playlist?list=PL2"_s);
        QVERIFY(!sheet->findChild<tk::ui::Field*>()->hasError());
        QTRY_VERIFY(sheet->findChild<tk::ui::Field*>()->hasError());
        link->setText(u"https://music.youtube.com/playlist?list=PL1"_s);
        QTRY_VERIFY(start->isEnabled());
        noFaults();
        start->click();
        QCOMPARE(lists().all().first().link, u"VLPL1"_s);
        QVERIFY(find<ui::OwnPage>() != nullptr);

        // Later the list behind the link has grown.
        answer.page.shelves = {{.songs = songs(u"dabc"_s)}};
        m_catalogue->pages[u"VLPL1"_s] = answer;
        m_window->findChild<QToolButton*>(u"ownMenu"_s)->click();
        item(u"Update from its link"_s)->trigger();
        QTRY_COMPARE(ids(lists().songs(lists().all().first().id)), u"abcd"_s);
    }

    void aPlaylistComesFromATable()
    {
        m_catalogue->found.songs = songs(u"ab"_s);
        press(u"Import"_s);
        auto* sheet = find<ui::ImportSheet>();
        sheet->findChild<tk::ui::SegmentBox*>()->segment(1)->click();
        noFaults();
        sheet->takeFile(file(u"likes.pdf"_s, "%PDF-1.7"));
        QVERIFY(!sheet->primaryButton()->isEnabled());
        noFaults();
        sheet->takeFile(file(u"Old_favourites.csv"_s, "Track Name,Artist Name(s)\nSong b,Mira Vale\n"
                                                      "Demo 4,Station Four\nSong a,Mira Vale\n"));
        QVERIFY(sheet->primaryButton()->isEnabled());
        noFaults();
        sheet->primaryButton()->click();
        QTRY_VERIFY(m_window->findChild<tk::ui::NoteBox*>(u"importResult"_s) != nullptr);
        noFaults();
        QStringList foot;
        for (const auto* button : sheet->findChildren<QPushButton*>()) {
            if (button->isVisible()) {
                foot.append(button->text());
            }
        }
        foot.removeAll(QString());
        QCOMPARE(foot.filter(u"Import"_s).size(), 0);
        QCOMPARE(foot.filter(u"Cancel"_s).size(), 0);
        QCOMPARE(foot.filter(u"Close"_s).size(), 1);
        QCOMPARE(foot.filter(u"Open it"_s).size(), 1);
        const Playlists::Playlist made = lists().all().first();
        QCOMPARE(made.name, u"Old favourites"_s);
        QVERIFY(made.imported);
        QCOMPARE(ids(lists().songs(made.id)), u"ba"_s);
        sheet->primaryButton()->click();
        QVERIFY(find<ui::OwnPage>() != nullptr);
    }

    void anImportWithoutInternetCanBeTriedAgain()
    {
        m_catalogue->found.error = services::CatalogueError::Offline;
        press(u"Import"_s);
        auto* sheet = find<ui::ImportSheet>();
        sheet->takeFile(file(u"One.csv"_s, "Track Name\nSong a\n"));
        sheet->primaryButton()->click();
        QTRY_VERIFY(sheet->primaryButton() != nullptr && sheet->primaryButton()->isEnabled());
        noFaults();
        QVERIFY(lists().all().isEmpty());
        m_catalogue->found = {.songs = songs(u"a"_s)};
        sheet->primaryButton()->click();
        QTRY_COMPARE(lists().all().size(), 1);
    }

    void ownFilesAreShownPlayedAndLetGo()
    {
        const QString music = m_dir->filePath(u"Music"_s);
        QVERIFY(writeMusic(
            music + u"/a.wav"_s,
            {.title = u"Fernlight"_s, .artist = u"Mira Vale"_s, .album = u"Late Hours"_s, .cover = Qt::red}));
        QVERIFY(writeMusic(music + u"/Old/b.wav"_s, {.title = u"Sugar Static"_s, .artist = u"Lolo Fey"_s}));
        m_window->openPlace(ui::MainWindow::YourFiles);
        auto* page = find<ui::FilesPage>();
        QVERIFY(shown(u"Choose a folder"_s) != nullptr);
        noFaults();
        ui::addMusicFolder(this->music(), music, m_window.get());
        QTRY_COMPARE(page->findChild<ui::SongList*>()->songs().size(), 2);
        QTRY_VERIFY(!m_files->isReading());
        QVERIFY(find<QPushButton>(u"playFiles"_s) != nullptr);
        noFaults();
        auto* by = page->findChild<tk::ui::SegmentBox*>();
        for (const int tab : {1, 2, 3}) {
            by->segment(tab)->click();
            QTRY_VERIFY(find<ui::CardTile>() != nullptr);
            noFaults();
        }
        m_window->openPage(m_files->albums().first());
        QVERIFY(m_window->findChild<ui::SongList*>() != nullptr);
        noFaults();
        m_window->goBack();

        m_window->search(u"mira"_s);
        find<tk::ui::SegmentBox>()->segment(5)->click();
        QTRY_VERIFY(find<ui::SongList>() != nullptr);
        QCOMPARE(find<ui::SongList>()->songs().size(), 1);
        noFaults();
        m_window->openPlace(ui::MainWindow::YourFiles);

        find<QPushButton>(u"musicFolders"_s)->click();
        auto* sheet = m_window->findChild<tk::ui::Sheet*>(u"musicFoldersSheet"_s);
        noFaults();
        auto* row = sheet->findChild<tk::ui::ListRow*>();
        row->findChild<QToolButton*>()->click();
        QVERIFY(m_files->folders().isEmpty());
        noFaults();
        find<tk::ui::Toast>()->actionButton()->click();
        QTRY_COMPARE(m_files->songs().size(), 2);
        sheet->finish(false);

        QVERIFY(QDir().rename(music, m_dir->filePath(u"away"_s)));
        m_files->look();
        QTRY_VERIFY(find<tk::ui::NoteBox>() != nullptr);
        QVERIFY(find<QPushButton>(u"playFiles"_s) == nullptr);
        noFaults();
    }

    void filesAreDroppedToPlay()
    {
        const QString good = m_dir->filePath(u"a.wav"_s);
        QVERIFY(writeMusic(good, {.title = u"Fernlight"_s}));
        const QString bad = file(u"bad.mp3"_s, "nothing");
        m_files->open({good, bad});
        QTRY_VERIFY(m_playback->queue().current().has_value());
        QCOMPARE(m_playback->queue().current()->title, u"Fernlight"_s);
        find<tk::ui::Toast>()->actionButton()->click();
        QVERIFY(m_window->findChild<tk::ui::Sheet*>(u"refusedFiles"_s) != nullptr);
        noFaults();
        QVERIFY(m_files->songs().isEmpty());
    }

    void aPlaylistIsKeptOfflineAndHeardThere()
    {
        FakeServer server(FakeAnswer{.body = "sound"});
        const qint64 id = lists().add({.name = u"Late trains"_s}, songs(u"ab"_s));
        for (const QString& one : {u"a"_s, u"b"_s}) {
            m_sounds->sounds.insert(one, {.songId = one, .url = server.address(u'/' + one)});
            m_sounds->ahead.append(one);
        }
        open(id);
        QTRY_VERIFY(find<QPushButton>(u"keepOffline"_s) != nullptr);
        auto* keep = find<QPushButton>(u"keepOffline"_s);
        QCOMPARE(keep->text(), u"Keep offline"_s);
        keep->click();
        QTRY_COMPARE(keep->text(), u"Remove from offline"_s);
        m_window->openPlace(ui::MainWindow::Offline);
        QTRY_VERIFY(find<QPushButton>(u"playOffline"_s) != nullptr);
        m_window->findChild<QAction*>(u"workOffline"_s)->trigger();
        QVERIFY(m_connection.isTurnedOff() && m_settings->worksOffline());
        m_window->search(u"song"_s);
        QTRY_VERIFY(m_window->findChildren<ui::SongRow*>().size() >= 2);
        m_window->findChild<QAction*>(u"workOffline"_s)->trigger();
        QVERIFY(!m_connection.isTurnedOff() && !m_settings->worksOffline());
        open(id);
        QTRY_VERIFY(find<QPushButton>(u"keepOffline"_s) != nullptr);
        find<QPushButton>(u"keepOffline"_s)->click();
        QCOMPARE(m_offline->keptCount(), 0);
    }

    void aRecapOnceThereIsEnough()
    {
        m_window->openPlace(ui::MainWindow::Recap);
        QTRY_VERIFY(find<tk::ui::EmptyState>() != nullptr);
        QVERIFY(find<QPushButton>(u"saveRecap"_s) == nullptr);
        m_window->openPlace(ui::MainWindow::Playlists);
        const QDateTime now(QDate(2026, 10, 14), QTime(20, 0));
        for (const Song& one : songs(u"abcdef"_s)) {
            m_library->addPlay(one, std::chrono::minutes(4), now);
        }
        m_library->addPlay(song(u"c"_s), std::chrono::minutes(4), now.addMonths(-1));
        m_window->openPlace(ui::MainWindow::Recap);
        QTRY_VERIFY(find<QPushButton>(u"saveRecap"_s) != nullptr);
        auto* page = find<ui::RecapPage>();
        QCOMPARE(find<QComboBox>(u"recapPeriod"_s)->count(), 2);
        QTRY_COMPARE(page->findChildren<ui::SongRow*>().size(), 5);
        const QString file = m_dir->filePath(u"recap.png"_s);
        QCOMPARE(page->savePicture(file), QString());
        QVERIFY(QImage(file).width() > page->width() && QImage(file).height() > 0);
        QVERIFY(!page->savePicture(m_dir->filePath(u"no/such.png"_s)).isEmpty());
        page->findChild<tk::ui::SegmentBox*>()->setCurrent(1);
        QCOMPARE(find<QComboBox>(u"recapPeriod"_s)->count(), 1);
        noFaults();
    }

    void aBackupIsSavedAndRestoredInItsSheet()
    {
        m_library->setLiked(song(u"a"_s), true);
        m_window->findChild<QAction*>(u"openBackup"_s)->trigger();
        auto* sheet = m_window->findChild<ui::BackupSheet*>();
        QVERIFY(sheet != nullptr);
        const auto said = [sheet] {
            const QList<tk::ui::NoteBox*> notes = sheet->findChildren<tk::ui::NoteBox*>();
            const auto shown =
                std::ranges::find_if(notes, [](const QWidget* note) { return !note->isHidden(); });
            return shown == notes.end() ? QString() : (*shown)->accessibleName();
        };
        const QString file = m_dir->filePath(u"likes.json"_s);
        sheet->saveTo(file);
        QCOMPARE(said().section(u' ', 0, 3), u"Saved as likes in"_s);
        sheet->restoreFrom(file);
        QCOMPARE(said(), u"Everything in this backup is here already."_s);
        m_library->setLiked(song(u"a"_s), false);
        sheet->restoreFrom(file);
        QCOMPARE(said(), u"Restored: 1 liked song."_s);
        QVERIFY(m_library->isLiked(u"a"_s));
        sheet->restoreFrom(m_dir->filePath(u"none"_s));
        QVERIFY(!said().isEmpty());
        noFaults();
    }

private:
    [[nodiscard]] ui::Music music()
    {
        return {*m_settings,    *m_catalogue,     *m_covers,          *m_library,  *m_files,
                *m_offline,     m_connection,     *m_lyrics,          *m_playback, m_others.engine,
                m_others.heard, m_others.proxies, m_others.supporter, m_places};
    }
    [[nodiscard]] Playlists& lists() { return m_library->playlists(); }
    void open(qint64 id) { m_window->openPage({.kind = core::Kind::Own, .id = QString::number(id)}); }

    template <class Part>
    [[nodiscard]] Part* find(const QString& name = {}) const
    {
        const QList<Part*> parts = m_window->findChildren<Part*>(name);
        for (Part* part : parts) {
            if (part->isVisible()) {
                return part;
            }
        }
        return nullptr;
    }
    [[nodiscard]] QPushButton* shown(const QString& text) const
    {
        for (auto* button : m_window->findChildren<QPushButton*>()) {
            if (button->text() == text && button->isVisible()) {
                return button;
            }
        }
        return nullptr;
    }
    void press(const QString& text)
    {
        QPushButton* button = shown(text);
        QVERIFY2(button != nullptr, qPrintable(text));
        button->click();
    }
    [[nodiscard]] QAction* item(const QString& text) const
    {
        for (auto* action : m_window->findChildren<QAction*>()) {
            if (action->text() == text) {
                return action;
            }
        }
        return nullptr;
    }
    QString file(const QString& name, const QByteArray& bytes) const
    {
        QFile file(m_dir->filePath(name));
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
            return {};
        }
        return file.fileName();
    }
    void noFaults()
    {
        QStringList faults;
        const bool clear = QTest::qWaitFor(
            [this, &faults] {
                return (faults =
                            (tk::ui::testing::allFaults(m_window.get()) + ui::outOfReach(m_window.get())))
                    .isEmpty();
            },
            500);
        QVERIFY2(clear, qPrintable(faults.join(u'\n')));
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<core::Settings> m_settings;
    std::unique_ptr<ui::Look> m_look;
    std::unique_ptr<FakeCatalogue> m_catalogue;
    std::unique_ptr<FakeSounds> m_sounds;
    std::unique_ptr<services::Player> m_player;
    std::unique_ptr<services::Playback> m_playback;
    std::unique_ptr<services::Covers> m_covers;
    std::unique_ptr<services::Library> m_library;
    std::unique_ptr<services::OwnFiles> m_files;
    services::Connection m_connection;
    std::unique_ptr<services::OfflineSongs> m_offline;
    QNetworkAccessManager m_network;
    std::unique_ptr<services::LyricsService> m_lyricsService;
    std::unique_ptr<services::SongLyrics> m_lyrics;
    ui::Places m_places;
    OtherParts m_others;
    std::unique_ptr<ui::MainWindow> m_window;
};

QTEST_MAIN(OwnPlaylistsTest)
#include "tst_own_playlists.moc"
