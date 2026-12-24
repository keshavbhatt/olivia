#include "ui/parts/playlist_sheets.h"

#include "services/library/library.h"
#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/lists.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/picture_button.h"
#include "ui/parts/places.h"
#include "ui/parts/playlist_cards.h"

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Playlists;

namespace {

constexpr int kAddToWidth = 420;
constexpr int kFolderWidth = 380;
constexpr int kLongestName = 120;
constexpr int kMostPicturePixels = 12000;
/// The last choice of the list of folders.
constexpr qint64 kAnother = -1;

core::Card linkTo(qint64 id)
{
    return {.kind = core::Kind::Own, .id = QString::number(id)};
}

} // namespace

PlaylistSheet::PlaylistSheet(const Music& music, const Playlists::Playlist& playlist, QWidget* parent)
    : Sheet(playlist.id == 0 ? tr("New playlist") : tr("Name and picture"), parent)
    , m_music(music)
    , m_playlist(playlist)
    , m_picture(new PictureButton(music.covers))
    , m_name(nullptr)
    , m_folders(nullptr)
    , m_newFolder(tk::ui::Field::line(tr("Name of the folder")))
{
    using namespace tk::ui;
    setObjectName(u"playlistSheet"_s);
    m_picture->setPicture(playlist.picture);
    connect(m_picture, &QAbstractButton::clicked, this, &PlaylistSheet::openPictureMenu);

    Field* name = Field::line(tr("Name"));
    m_name = name->lineEdit();
    m_name->setObjectName(u"playlistName"_s);
    m_name->setMaxLength(kLongestName);
    m_name->setText(playlist.name);
    m_name->selectAll();
    Field* folders = Field::combo(tr("Folder"));
    m_folders = folders->comboBox();
    m_folders->setObjectName(u"playlistFolder"_s);
    fillFolders();
    m_newFolder->lineEdit()->setMaxLength(kLongestName);
    m_newFolder->hide();

    auto* fields = new QVBoxLayout;
    fields->setSpacing(gap::groups());
    fields->addWidget(name);
    fields->addWidget(folders);
    fields->addWidget(m_newFolder);
    auto* row = new QHBoxLayout;
    row->setSpacing(gap::groups());
    row->addWidget(m_picture, 0, Qt::AlignTop);
    row->addLayout(fields, 1);
    body()->addLayout(row);

    const FootButtons foot = setFoot(playlist.id == 0 ? tr("Create") : tr("Save"));
    connect(foot.primary, &QPushButton::clicked, this, &PlaylistSheet::save);
    connect(m_name, &QLineEdit::textChanged, this, &PlaylistSheet::check);
    connect(m_newFolder->lineEdit(), &QLineEdit::textChanged, this, &PlaylistSheet::check);
    connect(m_folders, &QComboBox::activated, this, [this] {
        const bool another = m_folders->currentData().toLongLong() == kAnother;
        m_newFolder->setVisible(another);
        if (another) {
            m_newFolder->lineEdit()->setFocus(Qt::OtherFocusReason);
        }
        check();
    });
    check();
    m_name->setFocus();
}

PlaylistSheet::~PlaylistSheet() = default;

void PlaylistSheet::startWithFolder()
{
    m_folders->setFocus(Qt::OtherFocusReason);
}

void PlaylistSheet::fillFolders()
{
    m_folders->addItem(tr("No folder"), Playlists::kNoFolder);
    const QList<Playlists::Folder> folders = m_music.library.playlists().folders();
    for (const Playlists::Folder& folder : folders) {
        m_folders->addItem(folder.name, folder.id);
    }
    m_folders->addItem(tr("New folder..."), kAnother);
    m_folders->setCurrentIndex(qMax(0, m_folders->findData(m_playlist.folder)));
}

void PlaylistSheet::openPictureMenu()
{
    if (m_chosen.isNull() && m_playlist.picture.isEmpty()) {
        choosePicture();
        return;
    }
    auto* menu = new QMenu(m_picture);
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    connect(tk::ui::addMenuItem(menu, u"image"_s, tr("Choose another picture...")), &QAction::triggered, this,
            &PlaylistSheet::choosePicture);
    connect(tk::ui::addMenuItem(menu, u"x"_s, tr("Use the covers of its songs")), &QAction::triggered, this,
            [this] {
                m_chosen = {};
                m_playlist.picture.clear();
                m_picture->setPicture(QImage());
            });
    tk::ui::popUnder(menu, m_picture);
}

void PlaylistSheet::choosePicture()
{
    auto* dialog = new QFileDialog(this, tr("Choose a picture"),
                                   QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    dialog->setMimeTypeFilters(
        {u"image/jpeg"_s, u"image/png"_s, u"image/webp"_s, u"application/octet-stream"_s});
    connect(dialog, &QFileDialog::fileSelected, this, &PlaylistSheet::takePicture);
    dialog->open();
}

void PlaylistSheet::takePicture(const QString& file)
{
    QImageReader reader(file);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    const QImage image =
        size.width() > kMostPicturePixels || size.height() > kMostPicturePixels ? QImage() : reader.read();
    if (image.isNull()) {
        setFootLine(tk::ui::State::Error,
                    tr("%1 is not a picture Olivia can read.").arg(QFileInfo(file).fileName()));
        return;
    }
    m_chosen = image;
    m_picture->setPicture(image);
    check();
}

void PlaylistSheet::check()
{
    const bool named = !m_name->text().trimmed().isEmpty();
    const bool placed = m_folders->currentData().toLongLong() != kAnother ||
                        !m_newFolder->lineEdit()->text().trimmed().isEmpty();
    primaryButton()->setEnabled(named && placed);
    setFootLine(tk::ui::State::Note, !named    ? tr("It needs a name.")
                                     : !placed ? tr("The folder needs a name.")
                                               : QString());
    footLine()->setMarkShown(false);
}

qint64 PlaylistSheet::folder()
{
    const qint64 chosen = m_folders->currentData().toLongLong();
    return chosen == kAnother
               ? m_music.library.playlists().addFolder(m_newFolder->lineEdit()->text().trimmed())
               : chosen;
}

void PlaylistSheet::save()
{
    Playlists& playlists = m_music.library.playlists();
    Playlists::Playlist playlist = m_playlist;
    playlist.name = m_name->text().trimmed();
    playlist.folder = folder();
    if (!m_chosen.isNull()) {
        playlist.picture = playlists.keepPicture(m_chosen);
    }
    if (playlist.id != 0) {
        playlists.change(playlist);
        finish(true);
        return;
    }
    const core::Card made = linkTo(playlists.add(playlist, m_songs));
    QWidget* window = this->window();
    Places& places = m_music.places;
    const bool empty = m_songs.isEmpty();
    finish(true);
    if (empty) {
        places.open(made);
    } else {
        tk::ui::showToast(window, tr("%1 is among your playlists").arg(playlist.name), tr("Open"),
                          [&places, made] { places.open(made); });
    }
}

AddToSheet::AddToSheet(const Music& music, const QList<core::Song>& songs, QWidget* parent)
    : Sheet(tr("Add to a playlist"), parent)
    , m_music(music)
    , m_songs(songs)
    , m_none(new tk::ui::Paragraph)
{
    using namespace tk::ui;
    setObjectName(u"addToSheet"_s);
    setWidthPx(kAddToWidth);
    QLineEdit* field = searchField(tr("Find a playlist"));
    connect(field, &QLineEdit::textChanged, this, &AddToSheet::find);
    body()->addWidget(field);
    const Playlists& playlists = music.library.playlists();
    const QSet<qint64> with = songs.size() == 1 ? playlists.with(songs.first().id) : QSet<qint64>();
    QVBoxLayout* list = listColumn();
    const QList<Playlists::Playlist> all = playlists.all();
    for (const Playlists::Playlist& playlist : all) {
        auto* row = new ListRow(playlist.name);
        row->setLeadingIcon(u"list-music"_s);
        row->setNote(lineOf(playlist));
        if (with.contains(playlist.id)) {
            row->setUnavailable(tr("Already in it"));
        } else {
            row->setClickable(true);
            connect(row, &ListRow::clicked, this, [this, playlist] { add(playlist); });
        }
        list->addWidget(row);
        m_rows.append(row);
    }
    body()->addLayout(list);
    setTone(m_none, Tone::Muted);
    m_none->hide();
    body()->addWidget(m_none);

    QPushButton* fresh = button(tr("New playlist"), Kind::Default, Size::Default, u"plus"_s);
    connect(fresh, &QPushButton::clicked, this, [this] {
        QWidget* window = this->window();
        const Music parts = m_music;
        const QList<core::Song> chosen = m_songs;
        finish(false);
        openNewPlaylist(parts, chosen, window);
    });
    QPushButton* cancel = setCloseFoot();
    cancel->setText(tr("Cancel"));
    addFootLead(fresh);
    field->setFocus();
}

AddToSheet::~AddToSheet() = default;

void AddToSheet::find(const QString& words)
{
    bool some = false;
    for (tk::ui::ListRow* row : std::as_const(m_rows)) {
        const bool fits = row->title().contains(words.trimmed(), Qt::CaseInsensitive);
        row->setVisible(fits);
        some = some || fits;
    }
    m_none->setParagraph(tr("No playlist is called \"%1\".").arg(words.trimmed()));
    m_none->setVisible(!some);
}

void AddToSheet::add(const Playlists::Playlist& playlist)
{
    Playlists& playlists = m_music.library.playlists();
    const QList<core::Song> before = playlists.songs(playlist.id);
    const qsizetype added = playlists.addSongs(playlist.id, m_songs);
    QWidget* window = this->window();
    const QString text = m_songs.size() == 1 ? tr("%1 is in %2").arg(m_songs.first().title, playlist.name)
                                             : tr("%1 added to %2").arg(songCount(added), playlist.name);
    finish(true);
    tk::ui::showToast(window, text, tr("Undo"),
                      [&playlists, id = playlist.id, before] { playlists.setSongs(id, before); });
}

void openNewPlaylist(const Music& music, const QList<core::Song>& songs, QWidget* window, qint64 folder)
{
    auto* sheet = new PlaylistSheet(music, {.folder = folder}, window);
    sheet->setSongs(songs);
    sheet->open(window);
}

void openAddToPlaylist(const Music& music, const QList<core::Song>& songs, QWidget* window)
{
    if (music.library.playlists().all().isEmpty()) {
        openNewPlaylist(music, songs, window);
        return;
    }
    (new AddToSheet(music, songs, window))->open(window);
}

void openFolderSheet(const Music& music, QWidget* window, const Playlists::Folder& folder)
{
    using namespace tk::ui;
    const bool fresh = folder.id == 0;
    auto* sheet =
        new Sheet(fresh ? PlaylistSheet::tr("New folder") : PlaylistSheet::tr("Rename the folder"), window);
    sheet->setObjectName(u"folderSheet"_s);
    sheet->setWidthPx(kFolderWidth);
    Field* name = Field::line(PlaylistSheet::tr("Name"));
    QLineEdit* edit = name->lineEdit();
    edit->setMaxLength(kLongestName);
    sheet->body()->addWidget(name);
    QPushButton* done =
        sheet->setFoot(fresh ? PlaylistSheet::tr("Create") : PlaylistSheet::tr("Rename")).primary;
    const auto check = [edit, done, sheet] {
        const bool named = !edit->text().trimmed().isEmpty();
        done->setEnabled(named);
        sheet->setFootLine(State::Note, named ? QString() : PlaylistSheet::tr("It needs a name."));
        sheet->footLine()->setMarkShown(false);
    };
    QObject::connect(edit, &QLineEdit::textChanged, sheet, check);
    edit->setText(folder.name);
    edit->selectAll();
    check();
    QObject::connect(done, &QPushButton::clicked, sheet, [&library = music.library, edit, sheet, folder] {
        const QString text = edit->text().trimmed();
        if (folder.id == 0) {
            library.playlists().addFolder(text);
        } else {
            library.playlists().renameFolder(folder.id, text);
        }
        sheet->finish(true);
    });
    edit->setFocus();
    sheet->open(window);
}

} // namespace olivia::ui
