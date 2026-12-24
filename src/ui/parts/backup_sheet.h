#pragma once

#include "services/library/backup.h"
#include "tk/ui/overlays.h"
#include "ui/music.h"

namespace tk::ui {
class NoteBox;
}

namespace olivia::ui {

/// Saves what the listener has in one file, and adds what such a file holds.
class BackupSheet : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(BackupSheet)

public:
    explicit BackupSheet(const Music& music, QWidget* parent = nullptr);
    ~BackupSheet() override;

    void saveTo(const QString& file);
    void restoreFrom(const QString& file);

private:
    void askWhere();
    void askWhich();
    void tell(const QString& words, bool good);

    services::Backup m_backup;
    QWidget* m_choices;
    tk::ui::NoteBox* m_done;
    tk::ui::NoteBox* m_failed;
};

void openBackup(const Music& music, QWidget* window);

} // namespace olivia::ui
