#pragma once

#include "core/music/song_table.h"
#include "services/library/playlist_import.h"
#include "tk/ui/overlays.h"
#include "ui/music.h"

#include <QTimer>

class QPushButton;
class QStackedWidget;
class QVBoxLayout;

namespace tk::ui {
class Field;
class ProgressLine;
class SegmentBox;
class StatusLine;
} // namespace tk::ui

namespace olivia::ui {

/// Brings a playlist from elsewhere: one behind a link, or the list a playlist exporter wrote.
class ImportSheet : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ImportSheet)

public:
    ImportSheet(const Music& music, QWidget* parent);
    ~ImportSheet() override;

    /// Reads the table in `file`, as if it had been chosen.
    void takeFile(const QString& file);

private:
    enum class Step
    {
        Choosing,
        LookingUp,
        Done,
    };

    [[nodiscard]] QWidget* makeLinkPart();
    [[nodiscard]] QWidget* makeFilePart();
    void chooseFile();
    void onLinkTyped();
    void readLink();
    void onRead();
    void onMoved();
    void start();
    void openMade();
    void onLookedUp();
    void keep(const QString& name, const QString& link);
    void showFoot();
    void setStep(Step step);
    void showResult(qsizetype found);
    [[nodiscard]] bool isFromLink() const;

    Music m_music;
    services::PlaylistImport m_import;
    Step m_step = Step::Choosing;
    tk::ui::SegmentBox* m_ways;
    tk::ui::Field* m_link;
    tk::ui::StatusLine* m_linkState;
    QTimer m_typed;
    QString m_page;
    bool m_read = false;

    QWidget* m_linkPart;
    QWidget* m_filePart;
    QWidget* m_how;
    tk::ui::StatusLine* m_fileState;
    QPushButton* m_choose;
    tk::ui::ProgressLine* m_progress;
    QString m_name;
    QList<core::NamedSong> m_wanted;
    qint64 m_made = 0;
};

void openImport(const Music& music, QWidget* window);

} // namespace olivia::ui
