#include "core/settings/settings.h"
#include "fake_catalogue.h"
#include "fake_server.h"
#include "fake_sounds.h"
#include "other_parts.h"
#include "services/covers/covers.h"
#include "services/files/own_files.h"
#include "services/library/library.h"
#include "services/lyrics/song_lyrics.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/choices.h"
#include "tk/ui/overlays.h"
#include "tk/ui/shared.h"
#include "tk/ui/style.h"
#include "tk/ui/testing.h"
#include "tk/ui/text.h"
#include "ui/look.h"
#include "ui/parts/cover.h"
#include "ui/parts/lyrics_line.h"
#include "ui/parts/places.h"
#include "ui/parts/reach.h"
#include "ui/parts/seek_line.h"
#include "ui/parts/song_row.h"
#include "ui/parts/visualizer_view.h"
#include "ui/settings/settings_sheet.h"
#include "ui/shell/main_window.h"
#include "ui/shell/player_bar.h"
#include "ui/small/small_player.h"

#include <QApplication>
#include <QBuffer>
#include <QComboBox>
#include <QImage>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia;
using core::Settings;
using core::Song;
using services::Player;
using ui::SettingsPlace;

namespace {

QByteArray picture(const QColor& colour)
{
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(colour);
    QByteArray png;
    QBuffer buffer(&png);
    image.save(&buffer, "PNG");
    return png;
}

} // namespace

/// The Settings sheet, used by its own controls.
class SettingsTest : public QObject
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
        cleanup(); // Qt leaves it out after a test that was skipped before it began
        m_dir = std::make_unique<QTemporaryDir>();
        m_server = std::make_unique<FakeServer>(FakeAnswer{.body = tone(30)});
        m_server->answer(u"/green"_s, {.body = picture(QColor(20, 160, 90))});
        m_settings = std::make_unique<Settings>(m_dir->filePath(u"olivia.conf"_s));
        m_look = std::make_unique<ui::Look>(*qApp, *m_settings);
        tk::ui::setAnimationsOff(true);
        m_catalogue = std::make_unique<FakeCatalogue>();
        m_sounds = std::make_unique<FakeSounds>();
        for (const QString& id : {u"a"_s, u"b"_s}) {
            services::Sound sound;
            sound.songId = id;
            sound.url = m_server->address(u'/' + id);
            m_sounds->sounds.insert(id, sound);
        }
        m_covers = std::make_unique<services::Covers>(m_dir->filePath(u"covers"_s));
        m_player = std::make_unique<Player>(*m_sounds, "null");
        m_playback = std::make_unique<services::Playback>(*m_player, *m_catalogue, [](const QStringList&) {});
        m_library = std::make_unique<services::Library>(u":memory:"_s);
        m_files = std::make_unique<services::OwnFiles>(m_library->store(), QString());
        m_offline = std::make_unique<services::OfflineSongs>(
            m_library->store(), *m_sounds, [](const QString&) {}, m_dir->filePath(u"offline"_s));
        m_service = std::make_unique<services::LyricsService>(m_network, m_server->address(u"/api/"_s));
        m_lyrics = std::make_unique<services::SongLyrics>(m_library->store(), *m_service);
        m_music = std::make_unique<ui::Music>(ui::Music{.settings = *m_settings,
                                                        .catalogue = *m_catalogue,
                                                        .covers = *m_covers,
                                                        .library = *m_library,
                                                        .files = *m_files,
                                                        .offline = *m_offline,
                                                        .connection = m_connection,
                                                        .lyrics = *m_lyrics,
                                                        .playback = *m_playback,
                                                        .engine = m_others.engine,
                                                        .heard = m_others.heard,
                                                        .proxies = m_others.proxies,
                                                        .supporter = m_others.supporter,
                                                        .places = m_places});
        m_window = std::make_unique<ui::MainWindow>(*m_music, *m_look);
        m_window->resize(1280, 800);
        m_window->show();
        m_window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
    }

    void cleanup()
    {
        m_window.reset();
        m_playback.reset();
        m_player.reset();
        m_covers.reset();
        m_look.reset();
    }

    void searchFindsARowOnAnyPage()
    {
        tk::ui::SettingsSheet* sheet = open(SettingsPlace::Playback);
        sheet->searchField()->setText(u"proxy"_s);
        QTRY_VERIFY(named<QComboBox>(u"proxy"_s)->isVisible());
        QVERIFY(!named<QComboBox>(u"quality"_s)->isVisible());
    }

    void aChoiceIsStoredAtOnce()
    {
        open(SettingsPlace::Playback);
        choose(u"quality"_s, 2);
        QCOMPARE(m_settings->quality(), core::Settings::Quality::Low);
        choose(u"heardSpace"_s, 0);
        QCOMPARE(m_settings->heardSpace(), 0);
        open(SettingsPlace::Appearance);
        named<tk::ui::SegmentBox>(u"theme"_s)->segment(2)->click();
        QCOMPARE(m_settings->theme(), core::Settings::Theme::Black);
        named<tk::ui::SegmentBox>(u"textSize"_s)->segment(3)->click();
        QTRY_COMPARE(m_settings->textSize(), 1.5);
        QTRY_VERIFY(tk::ui::textSize() > 1.4);
        m_settings->setTextSize(1);
        QTRY_COMPARE(named<tk::ui::SegmentBox>(u"textSize"_s)->current(), 0);
        named<tk::ui::Switch>(u"moves"_s)->click();
        QVERIFY(!m_settings->moves());
    }

    void whatWasTurnedAwayCanBeAllowed()
    {
        m_library->setNotForMe(song(u"x"_s, u"Paper Boats"_s));
        m_library->setNotForMe({.kind = core::Kind::Artist, .id = u"UCx"_s, .title = u"Station Four"_s});
        open(SettingsPlace::Recommendations);
        named<QPushButton>(u"showNotForMe"_s)->click();
        QTRY_VERIFY(named<tk::ui::Sheet>(u"notForMeSheet"_s) != nullptr);
        const auto allow = [this] {
            const auto buttons = named<tk::ui::Sheet>(u"notForMeSheet"_s)->findChildren<QPushButton*>();
            for (QPushButton* button : buttons) {
                if (button->isVisible() && button->text() == u"Allow"_s) {
                    button->click();
                    return;
                }
            }
        };
        allow();
        QTRY_VERIFY(m_library->notForMe().isEmpty());
        // The rows are made anew.
        QTest::qWait(100);
        allow();
        QTRY_VERIFY(m_library->artistsNotForMe().isEmpty());
        named<tk::ui::Sheet>(u"notForMeSheet"_s)->requestClose();
        QTRY_VERIFY(named<QPushButton>(u"showNotForMe"_s)->isVisible());
        QVERIFY(!named<QPushButton>(u"showNotForMe"_s)->isEnabled());
    }

    void asksBeforeTheHistoryGoes()
    {
        m_library->addPlay(song(u"x"_s, u"Paper Boats"_s), 3min, QDateTime::currentDateTime());
        open(SettingsPlace::Recommendations);
        named<QPushButton>(u"clearHistory"_s)->click();
        QTRY_VERIFY(named<tk::ui::Sheet>(u"question"_s) != nullptr);
        named<tk::ui::Sheet>(u"question"_s)->cancelButton()->click();
        QCOMPARE(m_library->recentlyPlayed(5).size(), 1);
        QTRY_VERIFY(named<QPushButton>(u"clearHistory"_s)->isVisible());
        named<QPushButton>(u"clearHistory"_s)->click();
        QTRY_VERIFY(named<tk::ui::Sheet>(u"question"_s) != nullptr);
        named<tk::ui::Sheet>(u"question"_s)->primaryButton()->click();
        QVERIFY(m_library->recentlyPlayed(5).isEmpty());
        QTRY_VERIFY(!named<QPushButton>(u"clearHistory"_s)->isEnabled());
    }

    void aProxyIsReadBeforeItIsUsed()
    {
        open(SettingsPlace::Internet);
        auto* address = named<QLineEdit>(u"proxyAddress"_s);
        QVERIFY(!address->isVisible());
        choose(u"proxy"_s, 2);
        QTRY_VERIFY(address->isVisible());
        address->setText(u"what is this"_s);
        named<QPushButton>(u"testProxy"_s)->click();
        QVERIFY(m_settings->proxyAddress().isEmpty());
        address->setText(u"127.0.0.1:1"_s);
        named<QPushButton>(u"testProxy"_s)->click();
        QCOMPARE(m_settings->proxyAddress(), u"127.0.0.1:1"_s);
        QVERIFY(!named<QPushButton>(u"testProxy"_s)->isEnabled());
        QTRY_VERIFY(named<QPushButton>(u"testProxy"_s)->isEnabled());
    }

    void everyPageFitsAtEverySize_data()
    {
        QTest::addColumn<double>("size");
        QTest::newRow("usual") << 1.0;
        QTest::newRow("largest") << 1.5;
    }

    void everyPageFitsAtEverySize()
    {
        QFETCH(const double, size);
        m_settings->setTextSize(size);
        m_window->resize(m_window->minimumSize());
        tk::ui::SettingsSheet* sheet = open(SettingsPlace::Playback);
        for (int page = 0; page < sheet->pageCount(); ++page) {
            sheet->setCurrentPage(page);
            QStringList faults;
            const bool fits = QTest::qWaitFor([this, &faults] {
                faults = (tk::ui::testing::allFaults(m_window.get()) + ui::outOfReach(m_window.get()));
                return faults.isEmpty();
            });
            QVERIFY2(fits, qPrintable(faults.join(u'\n')));
        }
        m_settings->setTextSize(1);
    }

private:
    [[nodiscard]] static Song song(const QString& id, const QString& title)
    {
        Song song;
        song.id = id;
        song.title = title;
        song.artists = {{.name = u"Mira Vale"_s, .id = {}}};
        return song;
    }
    tk::ui::SettingsSheet* open(SettingsPlace place)
    {
        return ui::openSettings(*m_music, m_window.get(), place);
    }
    /// The latest one with this name.
    template <class Part>
    [[nodiscard]] Part* named(const QString& name) const
    {
        const QList<Part*> parts = m_window->findChildren<Part*>(name);
        return parts.isEmpty() ? nullptr : parts.last();
    }
    void choose(const QString& name, int index)
    {
        auto* list = named<QComboBox>(name);
        list->setCurrentIndex(index);
        Q_EMIT list->activated(index);
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<FakeServer> m_server;
    std::unique_ptr<core::Settings> m_settings;
    std::unique_ptr<ui::Look> m_look;
    std::unique_ptr<FakeCatalogue> m_catalogue;
    std::unique_ptr<FakeSounds> m_sounds;
    std::unique_ptr<services::Covers> m_covers;
    std::unique_ptr<Player> m_player;
    std::unique_ptr<services::Playback> m_playback;
    std::unique_ptr<services::Library> m_library;
    std::unique_ptr<services::OwnFiles> m_files;
    services::Connection m_connection;
    std::unique_ptr<services::OfflineSongs> m_offline;
    QNetworkAccessManager m_network;
    std::unique_ptr<services::LyricsService> m_service;
    std::unique_ptr<services::SongLyrics> m_lyrics;
    ui::Places m_places;
    OtherParts m_others;
    std::unique_ptr<ui::Music> m_music;
    std::unique_ptr<ui::MainWindow> m_window;
};

QTEST_MAIN(SettingsTest)
#include "tst_settings.moc"
