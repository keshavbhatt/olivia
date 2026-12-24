#include "ui/parts/import_sheet.h"

#include "services/library/library.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/fields.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/places.h"
#include "ui/parts/playlist_cards.h"

#include <QButtonGroup>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::CatalogueError;
using tk::ui::State;

namespace {

constexpr int kWidth = 540;
constexpr std::chrono::milliseconds kTyping(350);
constexpr qint64 kLargestTable = 20LL * 1024 * 1024;

QString troubleOf(CatalogueError error)
{
    return error == CatalogueError::Offline
               ? ImportSheet::tr("Could not reach the music service. Check the internet connection.")
               : ImportSheet::tr("This playlist could not be opened. It may be private or gone.");
}

} // namespace

ImportSheet::ImportSheet(const Music& music, QWidget* parent)
    : Sheet(tr("Import a playlist"), parent)
    , m_music(music)
    , m_import(music.catalogue)
    , m_ways(new tk::ui::SegmentBox({tr("From a link"), tr("From Spotify")}, 0, nullptr, nullptr,
                                    tk::ui::SegmentFit::Equal))
    , m_link(tk::ui::Field::line(tr("Link to a YouTube or YouTube Music playlist")))
    , m_linkState(new tk::ui::StatusLine(State::Busy, {}))
    , m_linkPart(nullptr)
    , m_filePart(nullptr)
    , m_how(nullptr)
    , m_fileState(new tk::ui::StatusLine(State::Error, {}))
    , m_choose(tk::ui::button(tr("Choose the file"), tk::ui::Kind::Default, tk::ui::Size::Default,
                              u"folder-open"_s))
    , m_progress(new tk::ui::ProgressLine)
{
    setObjectName(u"importSheet"_s);
    setWidthPx(kWidth);
    m_linkPart = makeLinkPart();
    m_filePart = makeFilePart();
    body()->addWidget(m_ways);
    body()->addWidget(m_linkPart);
    body()->addWidget(m_filePart);
    m_filePart->hide();
    connect(m_ways->group(), &QButtonGroup::idToggled, this, [this](int /*id*/, bool on) {
        if (on) {
            m_linkPart->setVisible(isFromLink());
            m_filePart->setVisible(!isFromLink());
            showFoot();
        }
    });
    connect(&m_import, &services::PlaylistImport::moved, this, &ImportSheet::onMoved);
    connect(&m_import, &services::PlaylistImport::finished, this,
            [this] { m_step == Step::LookingUp ? onLookedUp() : onRead(); });
    connect(setFoot(tr("Import")).primary, &QPushButton::clicked, this,
            [this] { m_step == Step::Done ? openMade() : start(); });
    primaryButton()->setObjectName(u"startImport"_s);
    setStep(Step::Choosing);
    m_link->lineEdit()->setFocus();
}

ImportSheet::~ImportSheet() = default;

bool ImportSheet::isFromLink() const
{
    return m_ways->current() == 0;
}

QWidget* ImportSheet::makeLinkPart()
{
    auto* part = new QWidget;
    auto* column = new QVBoxLayout(part);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::items());
    m_link->lineEdit()->setObjectName(u"importLink"_s);
    m_linkState->hide();
    column->addWidget(m_link);
    column->addWidget(m_linkState);
    m_typed.setSingleShot(true);
    m_typed.setInterval(kTyping);
    connect(&m_typed, &QTimer::timeout, this, &ImportSheet::readLink);
    connect(m_link->lineEdit(), &QLineEdit::textChanged, this, &ImportSheet::onLinkTyped);
    return part;
}

QWidget* ImportSheet::makeFilePart()
{
    using namespace tk::ui;
    auto* part = new QWidget;
    auto* column = new QVBoxLayout(part);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::items());
    m_how =
        new Paragraph(tr("Save your playlist as a CSV file with a playlist exporter in your browser, then "
                         "choose the file here. Olivia looks up every song by its name and artist."));
    m_fileState->hide();
    m_progress->setRing(true);
    m_progress->hide();
    column->addWidget(m_how);
    column->addWidget(m_fileState);
    column->addWidget(m_choose, 0, Qt::AlignLeading);
    column->addWidget(m_progress);
    connect(m_choose, &QPushButton::clicked, this, &ImportSheet::chooseFile);
    return part;
}

void ImportSheet::onLinkTyped()
{
    m_import.stop();
    m_read = false;
    m_page.clear();
    m_link->setError({});
    m_linkState->hide();
    m_typed.start();
    showFoot();
}

void ImportSheet::readLink()
{
    const QString link = m_link->lineEdit()->text().trimmed();
    if (link.isEmpty()) {
        return;
    }
    m_page = services::playlistPageOf(link);
    if (m_page.isEmpty()) {
        m_link->setError(tr("This link is not a YouTube playlist."));
        return;
    }
    m_linkState->setState(State::Busy);
    m_linkState->setText(tr("Reading the playlist..."));
    m_linkState->show();
    m_import.readPage(m_page);
}

void ImportSheet::onRead()
{
    if (m_import.error() != CatalogueError::None) {
        m_linkState->hide();
        m_link->setError(troubleOf(m_import.error()));
        return;
    }
    m_read = true;
    m_linkState->setState(State::Success);
    m_linkState->setText(tr("%1, %2").arg(m_import.name(), songCount(m_import.songs().size())));
    showFoot();
}

void ImportSheet::onMoved()
{
    if (m_step == Step::LookingUp) {
        const auto done = static_cast<double>(m_import.done());
        m_progress->setFraction(done / static_cast<double>(m_import.total()));
        m_progress->setCount(tr("%1 of %2 songs").arg(m_import.done()).arg(m_import.total()));
    } else {
        m_linkState->setText(tr("Reading the playlist... %1").arg(songCount(m_import.songs().size())));
    }
}

void ImportSheet::chooseFile()
{
    auto* dialog = new QFileDialog(this, tr("Choose the file"),
                                   QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
                                   tr("Tables (*.csv);;All files (*)"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    connect(dialog, &QFileDialog::fileSelected, this, &ImportSheet::takeFile);
    dialog->open();
}

void ImportSheet::takeFile(const QString& file)
{
    m_ways->setCurrent(1);
    QFile table(file);
    const bool readable = table.size() <= kLargestTable && table.open(QIODevice::ReadOnly);
    m_wanted = readable ? core::songsInTable(table.readAll()) : QList<core::NamedSong>();
    m_name = QFileInfo(file).completeBaseName().replace(u'_', u' ').simplified();
    if (m_wanted.isEmpty()) {
        m_fileState->setState(State::Error);
        m_fileState->setText(tr("No songs were found in %1. Choose the CSV file from the exporter.")
                                 .arg(QFileInfo(file).fileName()));
    } else {
        m_fileState->setState(State::Success);
        m_fileState->setText(tr("%1, %2").arg(m_name, songCount(m_wanted.size())));
    }
    m_how->hide();
    m_fileState->show();
    m_choose->setText(tr("Choose another file"));
    showFoot();
}

void ImportSheet::setStep(Step step)
{
    m_step = step;
    const bool choosing = step == Step::Choosing;
    m_ways->setEnabled(choosing);
    m_choose->setVisible(choosing);
    m_progress->setVisible(step == Step::LookingUp);
    if (!choosing) {
        m_how->hide();
        m_fileState->hide();
    }
    primaryButton()->setVisible(choosing);
    cancelButton()->setText(step == Step::Done ? tr("Close") : tr("Cancel"));
    showFoot();
}

void ImportSheet::showFoot()
{
    if (m_step != Step::Choosing) {
        setFootLine(State::Note, {});
        return;
    }
    const bool ready = isFromLink() ? m_read : !m_wanted.isEmpty();
    primaryButton()->setEnabled(ready);
    const bool nothing = !isFromLink() && m_wanted.isEmpty() && !m_fileState->isVisibleTo(this);
    setFootLine(State::Note, nothing ? tr("Choose a file first.") : QString());
    footLine()->setMarkShown(false);
}

void ImportSheet::keep(const QString& name, const QString& link)
{
    m_made = m_music.library.playlists().add({.name = name, .link = link, .imported = link.isEmpty()},
                                             m_import.songs());
}

void ImportSheet::openMade()
{
    Places& places = m_music.places;
    const core::Card made{.kind = core::Kind::Own, .id = QString::number(m_made)};
    finish(true);
    places.open(made);
}

void ImportSheet::start()
{
    if (isFromLink()) {
        keep(m_import.name(), m_page);
        openMade();
        return;
    }
    setStep(Step::LookingUp);
    m_progress->setWords(tr("Looking up %1").arg(m_name));
    m_import.lookUp(m_wanted);
    if (m_step == Step::LookingUp) {
        onMoved();
    }
}

void ImportSheet::onLookedUp()
{
    if (m_import.error() != CatalogueError::None) {
        setStep(Step::Choosing);
        m_fileState->setState(State::Error);
        m_fileState->setText(
            m_import.error() == CatalogueError::Offline
                ? troubleOf(m_import.error())
                : tr("The music service does not answer so many questions now. Try again later."));
        m_fileState->show();
        return;
    }
    const qsizetype found = m_import.songs().size();
    if (found > 0) {
        keep(m_name, {});
    }
    setStep(Step::Done);
    showResult(found);
}

void ImportSheet::showResult(qsizetype found)
{
    using namespace tk::ui;
    m_filePart->hide();
    auto* note = new NoteBox(found > 0 ? State::Success : State::Error, {});
    if (found > 0) {
        const QString name = u"<b>"_s + m_name.toHtmlEscaped() + u"</b>"_s;
        note->setRichText(tr("%1 imported: %2 of %3 songs.").arg(name).arg(found).arg(m_wanted.size()));
    } else {
        note->setText(tr("None of the songs in %1 were found.").arg(m_name));
    }
    note->setObjectName(u"importResult"_s);
    body()->addWidget(note);
    if (const QList<core::NamedSong>& missing = m_import.missing(); !missing.isEmpty() && found > 0) {
        auto* list = new QVBoxLayout;
        list->setSpacing(gap::related());
        list->addWidget(label(tr("Not found"), Role::BodyStrong));
        for (const core::NamedSong& song : missing) {
            list->addWidget(
                new Paragraph(QString(u"\u2022 "_s + song.title +
                                      (song.artist.isEmpty() ? QString() : QString(u", "_s + song.artist)))));
        }
        body()->addLayout(list);
    }
    if (found > 0) {
        primaryButton()->setText(tr("Open it"));
        primaryButton()->show();
        primaryButton()->setFocus();
    }
}

void openImport(const Music& music, QWidget* window)
{
    (new ImportSheet(music, window))->open(window);
}

} // namespace olivia::ui
