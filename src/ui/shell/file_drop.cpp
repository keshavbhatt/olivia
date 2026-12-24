#include "ui/shell/file_drop.h"

#include "services/files/own_files.h"
#include "services/files/tags.h"
#include "services/playback/playback.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/shared.h"
#include "tk/ui/style.h"

#include <QFileInfo>
#include <QMimeData>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr qsizetype kMostNamed = 200;

QStringList filesOf(const QMimeData* data)
{
    QStringList files;
    const QList<QUrl> urls = data->urls();
    for (const QUrl& url : urls) {
        if (url.isLocalFile()) {
            files.append(url.toLocalFile());
        }
    }
    return files;
}

} // namespace

FileDrop::FileDrop(const Music& music, QWidget* window)
    : QObject(window)
    , m_music(music)
    , m_window(window)
{
    const auto judge = [](const QMimeData* data) -> tk::ui::DropVerdict {
        const QStringList files = filesOf(data);
        const bool some = std::ranges::any_of(files, [](const QString& file) {
            return services::isMusicFile(file) || QFileInfo(file).isDir();
        });
        if (some) {
            return {.takes = true,
                    .title = tr("Drop to play"),
                    .note = tr("The files play now and stay where they are.")};
        }
        return {.takes = false,
                .title = tr("These files cannot be played"),
                .note = tr("Olivia plays music files and folders of them.")};
    };
    auto* area = new tk::ui::DropArea(window, judge);
    connect(area, &tk::ui::DropArea::dropped, this,
            [this](const QMimeData* data) { m_music.files.open(filesOf(data)); });
    connect(&music.files, &services::OwnFiles::opened, this, &FileDrop::play);
}

FileDrop::~FileDrop() = default;

void FileDrop::play(const QList<core::Song>& songs, const QStringList& refused)
{
    if (!songs.isEmpty()) {
        m_music.playback.play(songs, 0, tr("the files you opened"));
    }
    if (refused.isEmpty() && !songs.isEmpty()) {
        return;
    }
    if (refused.isEmpty()) {
        tk::ui::showToast(m_window, tr("There is no music in there."), {}, {}, tk::ui::State::Error);
        return;
    }
    const QString left = refused.size() == 1
                             ? tr("1 file is not music or is damaged.")
                             : tr("%L1 files are not music or are damaged.").arg(refused.size());
    const QString plays =
        songs.size() == 1 ? tr("Playing 1 song.") : tr("Playing %L1 songs.").arg(songs.size());
    tk::ui::showToast(
        m_window, songs.isEmpty() ? left : QString(plays + u' ' + left), tr("Show them"),
        [this, refused] { showRefused(refused); }, tk::ui::State::Error);
}

void FileDrop::showRefused(const QStringList& refused)
{
    using namespace tk::ui;
    auto* sheet = new Sheet(tr("Files that cannot be played"), m_window);
    sheet->setObjectName(u"refusedFiles"_s);
    auto* list = new QVBoxLayout;
    list->setSpacing(gap::tight());
    for (const QString& path : refused.first(std::min(kMostNamed, refused.size()))) {
        const QFileInfo file(path);
        auto* row = new ListRow(file.fileName());
        row->setFileName(true);
        row->setNote(file.path());
        list->addWidget(row);
    }
    sheet->body()->addLayout(list);
    sheet->setCloseFoot();
    sheet->open(m_window);
}

} // namespace olivia::ui
