#pragma once

#include "core/music/song.h"
#include "services/lyrics/lyrics_service.h"
#include "tk/ui/overlays.h"
#include "ui/music.h"

#include <QTimer>

class QLineEdit;

namespace tk::ui {
class ListRow;
class StatusLine;
} // namespace tk::ui

namespace olivia::ui {

/// Looks for other lyrics for a song and lets the listener choose.
class LyricsSheet : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LyricsSheet)

public:
    LyricsSheet(const Music& music, const core::Song& song, QWidget* parent = nullptr);
    ~LyricsSheet() override;

private:
    void search();
    void onFound(const services::LyricsAnswer& answer);
    void choose(int index);
    void use();
    void tell(tk::ui::State state, const QString& words);

    Music m_music;
    core::Song m_song;
    QLineEdit* m_words;
    QWidget* m_list;
    tk::ui::StatusLine* m_line;
    QTimer m_typing;
    /// Counts the searches, so that a late answer to an earlier one is not shown.
    int m_searches = 0;
    QString m_asked;
    QList<services::FoundLyrics> m_found;
    QList<tk::ui::ListRow*> m_rows;
    int m_chosen = -1;
};

void openLyricsSearch(const Music& music, const core::Song& song, QWidget* window);

} // namespace olivia::ui
