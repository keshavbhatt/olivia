#include "ui/parts/backup_sheet.h"

#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLocale>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kWidth = 540;

QString documents()
{
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

QWidget* choice(const QString& title, const QString& words, QPushButton* act)
{
    using namespace tk::ui;
    auto* text = new QVBoxLayout;
    text->setSpacing(gap::tight());
    text->addWidget(label(title, Role::BodyStrong));
    auto* line = new Paragraph(words);
    setRole(line, Role::Small);
    setTone(line, Tone::Muted);
    text->addWidget(line);
    auto* part = new QWidget;
    auto* row = new QHBoxLayout(part);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::groups());
    row->addLayout(text, 1);
    row->addWidget(act, 0, Qt::AlignVCenter);
    return part;
}

QString inWords(const services::Backup::Added& added)
{
    const QLocale locale;
    QStringList parts;
    if (added.liked > 0) {
        parts << (added.liked == 1 ? BackupSheet::tr("1 liked song")
                                   : BackupSheet::tr("%1 liked songs").arg(locale.toString(added.liked)));
    }
    if (added.playlists > 0) {
        parts << (added.playlists == 1
                      ? BackupSheet::tr("1 playlist")
                      : BackupSheet::tr("%1 playlists").arg(locale.toString(added.playlists)));
    }
    if (added.plays > 0) {
        parts << BackupSheet::tr("your listening history");
    }
    if (!added.anything) {
        return BackupSheet::tr("Everything in this backup is here already.");
    }
    if (parts.isEmpty()) {
        return BackupSheet::tr("Restored.");
    }
    return BackupSheet::tr("Restored: %1.").arg(locale.createSeparatedList(parts));
}

} // namespace

BackupSheet::BackupSheet(const Music& music, QWidget* parent)
    : Sheet(tr("Back up or restore"), parent)
    , m_backup(music.library, music.settings, music.offline)
    , m_choices(new QWidget)
    , m_done(new tk::ui::NoteBox(tk::ui::State::Success, {}))
    , m_failed(new tk::ui::NoteBox(tk::ui::State::Error, {}))
{
    using namespace tk::ui;
    setObjectName(u"backupSheet"_s);
    setWidthPx(kWidth);
    QPushButton* save = button(tr("Save a backup"), tk::ui::Kind::Default, Size::Default, u"download"_s);
    QPushButton* restore =
        button(tr("Choose a backup"), tk::ui::Kind::Default, Size::Default, u"folder-open"_s);
    connect(save, &QPushButton::clicked, this, &BackupSheet::askWhere);
    connect(restore, &QPushButton::clicked, this, &BackupSheet::askWhich);
    auto* column = new QVBoxLayout(m_choices);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::groups());
    column->addWidget(choice(tr("Back up"), tr("Likes, playlists, history and settings in one file"), save));
    column->addWidget(
        choice(tr("Restore"), tr("Adds what a backup holds. Nothing here is removed."), restore));
    auto* line = new Paragraph(tr("Songs kept offline are not in the backup. They are fetched again."));
    setRole(line, Role::Small);
    setTone(line, Tone::Muted);
    column->addWidget(line);
    m_done->hide();
    m_failed->hide();
    body()->addWidget(m_done);
    body()->addWidget(m_failed);
    body()->addWidget(m_choices);
    setCloseFoot();
}

BackupSheet::~BackupSheet() = default;

void BackupSheet::askWhere()
{
    const QString file = QFileDialog::getSaveFileName(
        this, tr("Save a backup"), QDir(documents()).filePath(services::Backup::fileName()),
        tr("Olivia backup (*.json)"));
    if (!file.isEmpty()) {
        saveTo(file);
    }
}

void BackupSheet::askWhich()
{
    const QString file =
        QFileDialog::getOpenFileName(this, tr("Choose a backup"), documents(), tr("Olivia backup (*.json)"));
    if (!file.isEmpty()) {
        restoreFrom(file);
    }
}

void BackupSheet::saveTo(const QString& file)
{
    const QString problem = m_backup.save(file);
    const QFileInfo saved(file);
    tell(problem.isEmpty() ? tr("Saved as %1 in %2.").arg(saved.completeBaseName(), saved.dir().dirName())
                           : tr("The backup could not be saved: %1").arg(problem),
         problem.isEmpty());
}

void BackupSheet::restoreFrom(const QString& file)
{
    const services::Backup::Added added = m_backup.restore(file);
    tell(added.problem.isEmpty() ? inWords(added) : added.problem, added.problem.isEmpty());
}

void BackupSheet::tell(const QString& words, bool good)
{
    (good ? m_done : m_failed)->setText(words);
    m_done->setVisible(good);
    m_failed->setVisible(!good);
    // After a failure the choices are still wanted.
    m_choices->setVisible(!good);
}

void openBackup(const Music& music, QWidget* window)
{
    (new BackupSheet(music, window))->open(window);
}

} // namespace olivia::ui
