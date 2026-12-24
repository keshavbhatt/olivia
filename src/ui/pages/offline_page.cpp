#include "ui/pages/offline_page.h"

#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/head_fold.h"
#include "ui/parts/music_folders.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/play_actions.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"
#include "ui/parts/song_list.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedLayout>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::OfflineSongs;

OfflinePage::OfflinePage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_head(new tk::ui::PageHead(tr("Offline")))
    , m_play(tk::ui::button(tr("Play all"), tk::ui::Kind::Primary, tk::ui::Size::Default, u"play"_s))
    , m_trouble(new tk::ui::NoteBox(tk::ui::State::Error, {}, tr("Try again")))
    , m_off(new tk::ui::NoteBox(tk::ui::State::Note, {}, tr("Go online")))
    , m_working(new QWidget)
    , m_progress(new tk::ui::ProgressLine)
    , m_songs(new SongList(music))
    , m_body(new QStackedLayout)
{
    using namespace tk::ui;
    setObjectName(u"offlinePage"_s);
    m_play->setObjectName(u"playOffline"_s);
    m_head->addAction(m_play);
    new HeadFold(m_head);
    QPushButton* stop = button(tr("Stop"), tk::ui::Kind::Default, Size::Small);
    stop->setObjectName(u"stopKeeping"_s);
    auto* working = new QHBoxLayout(m_working);
    working->setContentsMargins(0, 0, 0, 0);
    working->setSpacing(gap::items());
    working->addWidget(m_progress, 1);
    working->addWidget(stop);
    auto* head = new QVBoxLayout;
    head->setContentsMargins(pad::page(), 0, pad::page(), 0);
    head->setSpacing(gap::groups());
    head->addWidget(m_head);
    head->addWidget(m_trouble);
    head->addWidget(m_off);
    head->addWidget(m_working);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, gap::tight(), 0, 0);
    column->setSpacing(gap::groups());
    column->addLayout(head);
    column->addLayout(m_body, 1);

    m_songs->setTroubleShown(true);
    auto* page = new QWidget;
    QVBoxLayout* rows = pageColumn(page);
    rows->addWidget(m_songs);
    rows->addStretch();
    m_body->addWidget(scrolled(page, rows));
    auto* none = new EmptyState(
        u"download"_s, tr("Nothing kept offline"),
        tr("Press Keep offline on a song, an album or a playlist to hear it without internet."));
    QPushButton* liked = button(tr("Open liked songs"), tk::ui::Kind::Default, Size::Default, u"heart"_s);
    connect(liked, &QPushButton::clicked, this, &OfflinePage::likedRequested);
    none->addAction(liked);
    m_body->addWidget(scrolled(none));

    connect(m_play, &QPushButton::clicked, this, [this] {
        playAll(m_music,
                {.songs = m_music.offline.keptSongs(),
                 .name = tr("songs kept offline"),
                 .subject = tr("Your offline songs")},
                this);
    });
    connect(stop, &QPushButton::clicked, this,
            [this] { m_music.offline.stop(m_music.offline.batch().name); });
    connect(m_trouble->actionButton(), &QPushButton::clicked, this, [this] { m_music.offline.retry(); });
    connect(m_off->actionButton(), &QPushButton::clicked, this, [this] { setWorksOffline(m_music, false); });
    connect(m_songs, &SongList::songClicked, this,
            [this](int index) { m_music.playback.play(m_songs->songs(), index, tr("songs kept offline")); });
    connect(&music.offline, &OfflineSongs::changed, this, &OfflinePage::refresh);
    connect(&music.offline, &OfflineSongs::moved, this, &OfflinePage::showProgress);
    connect(&music.connection, &services::Connection::changed, this, &OfflinePage::refresh);
    refresh();
}

OfflinePage::~OfflinePage() = default;

void OfflinePage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
}

void OfflinePage::refresh()
{
    const OfflineSongs& offline = m_music.offline;
    const qsizetype kept = offline.keptCount();
    m_head->setSubtitle(
        kept == 0 ? QString()
                  : tr("%1, %2 on this computer").arg(songCountText(kept), sizeText(offline.bytes())));
    m_play->setVisible(kept > 0);
    if (isVisible()) {
        m_songs->setSongs(offline.songs());
        m_body->setCurrentIndex(m_songs->songs().isEmpty() ? 1 : 0);
    }
    showTrouble();
    showProgress();
}

void OfflinePage::showTrouble()
{
    const OfflineSongs& offline = m_music.offline;
    const qsizetype waiting = offline.waiting();
    const bool off = m_music.connection.isTurnedOff();
    const bool full = offline.problem() == OfflineSongs::Problem::DiskFull;
    const bool lost = offline.problem() == OfflineSongs::Problem::Offline;
    m_trouble->setVisible(waiting > 0 && !off && (full || lost));
    m_off->setVisible(waiting > 0 && off);
    if (waiting == 0) {
        return;
    }
    const QString name = offline.batch().name;
    const QString what = waiting == 1 ? tr("1 song of %1 is waiting.").arg(name)
                                      : tr("%1 songs of %2 are waiting.").arg(waiting).arg(name);
    m_off->setText(tr("You are working offline.") + u' ' + what);
    m_trouble->setText((full ? tr("The disk is full.") : tr("Songs cannot be fetched right now.")) + u' ' +
                       what);
}

void OfflinePage::showProgress()
{
    const OfflineSongs& offline = m_music.offline;
    const bool goes = !offline.current().isEmpty();
    m_working->setVisible(goes);
    if (!goes) {
        return;
    }
    const OfflineSongs::Batch batch = offline.batch();
    m_progress->setWords(tr("Keeping %1").arg(batch.name));
    m_progress->setCount(tr("%1 of %2 songs").arg(batch.kept).arg(batch.total));
    m_progress->setFraction((static_cast<double>(batch.kept) + (offline.percent() / 100.0)) /
                            static_cast<double>(batch.total));
}

} // namespace olivia::ui
