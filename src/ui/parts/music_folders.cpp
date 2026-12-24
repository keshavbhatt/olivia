#include "ui/parts/music_folders.h"

#include "core/settings/settings.h"
#include "services/files/own_files.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QDir>
#include <QFileDialog>
#include <QPushButton>
#include <QStandardPaths>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::OwnFiles;

namespace {

constexpr int kSheetWidth = 520;

} // namespace

MusicFolders::MusicFolders(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_rows(new QVBoxLayout)
{
    using namespace tk::ui;
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::groups());
    auto* folders = new QVBoxLayout;
    folders->setSpacing(gap::related());
    folders->addWidget(label(tr("Music folders"), Role::BodyStrong));
    folders->addLayout(m_rows);
    QPushButton* add = button(tr("Add a folder"), Kind::Default, Size::Small, u"folder-plus"_s);
    add->setObjectName(u"addMusicFolder"_s);
    connect(add, &QPushButton::clicked, this, [this] { chooseMusicFolder(m_music, window()); });
    folders->addWidget(add, 0, Qt::AlignLeading);
    column->addLayout(folders);
    auto* looks = new Switch(tr("Look for new files by itself"));
    looks->setChecked(music.settings.looksForFiles());
    connect(looks, &QAbstractButton::toggled, this, [this](bool on) {
        m_music.settings.setLooksForFiles(on);
        m_music.files.setWatching(on);
    });
    column->addWidget(looks);
    connect(&music.files, &OwnFiles::changed, this, &MusicFolders::refresh);
    refresh();
}

MusicFolders::~MusicFolders() = default;

void MusicFolders::refresh()
{
    using namespace tk::ui;
    if (m_list != nullptr) {
        m_list->hide();
        m_list->deleteLater();
    }
    m_list = new QWidget;
    auto* rows = new QVBoxLayout(m_list);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(gap::tight());
    for (const OwnFiles::Folder& folder : m_music.files.folders()) {
        auto* row = new ListRow(QDir::toNativeSeparators(folder.path));
        row->setFileName(true);
        row->setLeadingIcon(u"folder"_s);
        const QString songs = songCountText(folder.songs);
        row->setNote(folder.there ? songs : tr("%1, not connected").arg(songs));
        QToolButton* stop =
            iconButton(u"x"_s, tr("Stop using this folder. The files stay."), {}, Kind::Flat, Size::Small);
        connect(stop, &QToolButton::clicked, this, [this, id = folder.id] { remove(id); });
        row->addAction(stop);
        rows->addWidget(row);
    }
    if (m_music.files.folders().isEmpty()) {
        rows->addWidget(label(tr("No folder yet."), Role::Body, Tone::Muted));
    }
    m_rows->addWidget(m_list);
}

void MusicFolders::remove(qint64 id)
{
    const QList<OwnFiles::Folder> folders = m_music.files.folders();
    for (const OwnFiles::Folder& folder : folders) {
        if (folder.id == id) {
            m_music.files.removeFolder(id);
            tk::ui::showToast(
                window(), tr("%1 is no longer used. Its files stay where they are.").arg(folder.name()),
                tr("Undo"), [&files = m_music.files, path = folder.path] { files.addFolder(path); });
        }
    }
}

void chooseMusicFolder(const Music& music, QWidget* window)
{
    auto* dialog = new QFileDialog(window, MusicFolders::tr("Choose a folder of music"),
                                   QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::Directory);
    dialog->setOption(QFileDialog::ShowDirsOnly);
    QObject::connect(dialog, &QFileDialog::fileSelected, window,
                     [music, window](const QString& path) { addMusicFolder(music, path, window); });
    dialog->open();
}

void addMusicFolder(const Music& music, const QString& path, QWidget* window)
{
    if (!music.files.addFolder(path)) {
        tk::ui::showToast(window, MusicFolders::tr("Olivia already uses this folder."));
    }
}

void openMusicFolders(const Music& music, QWidget* window)
{
    auto* sheet = new tk::ui::Sheet(MusicFolders::tr("Folders"), window);
    sheet->setObjectName(u"musicFoldersSheet"_s);
    sheet->setWidthPx(kSheetWidth);
    sheet->body()->addWidget(new MusicFolders(music));
    sheet->setCloseFoot();
    sheet->open(window);
}

QString songCountText(qsizetype songs)
{
    return songs == 1 ? MusicFolders::tr("1 song") : MusicFolders::tr("%L1 songs").arg(songs);
}

QString musicFoldersText(const Music& music)
{
    qsizetype songs = 0;
    qsizetype folders = 0;
    for (const OwnFiles::Folder& folder : music.files.folders()) {
        songs += folder.there ? folder.songs : 0;
        folders += folder.there ? 1 : 0;
    }
    if (folders == 0) {
        return {};
    }
    return folders == 1 ? MusicFolders::tr("%1 in 1 folder").arg(songCountText(songs))
                        : MusicFolders::tr("%1 in %L2 folders").arg(songCountText(songs)).arg(folders);
}

} // namespace olivia::ui
