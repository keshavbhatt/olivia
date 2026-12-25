#pragma once

#include "services/engine/engine.h"
#include "services/home/home_music.h"
#include "ui/music.h"

#include <QWidget>

class QVBoxLayout;

namespace tk::ui {
class NoteBox;
class PageHead;
class ProgressLine;
} // namespace tk::ui

namespace olivia::ui {

class CardShelf;
class MoodGrid;

/// Music at once: mixes and shelves that grow from what was heard and liked, and at a first
/// start what is popular and moods to start from.
class HomePage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(HomePage)

public:
    explicit HomePage(const Music& music, QWidget* parent = nullptr);
    ~HomePage() override;

    void setEngine(const services::Engine::Status& engine);

Q_SIGNALS:
    /// Look for the playback engine, or a newer one, now.
    void engineWanted();

protected:
    void showEvent(QShowEvent* event) override;

private:
    void addNotes(QVBoxLayout* column);
    void addShelves(QVBoxLayout* column);
    void showNotes();
    void showEngine();
    void showShelves();
    [[nodiscard]] QString becauseTitle() const;
    [[nodiscard]] QString popularTitle() const;
    void showOffline();

    Music m_music;
    services::HomeMusic m_home;
    services::Engine::Status m_engine{.state = services::Engine::State::Ready};
    tk::ui::PageHead* m_head;
    QWidget* m_busy;
    tk::ui::ProgressLine* m_fetching;
    tk::ui::NoteBox* m_noEngine;
    tk::ui::NoteBox* m_noSound;
    tk::ui::NoteBox* m_noAnswer;
    tk::ui::NoteBox* m_offline;
    CardShelf* m_mixes;
    CardShelf* m_because;
    CardShelf* m_new;
    CardShelf* m_recent;
    CardShelf* m_popular;
    CardShelf* m_kept;
    CardShelf* m_files;
    QWidget* m_moodShelf;
    MoodGrid* m_moods;
    /// What the listener has elsewhere already.
    QWidget* m_bring;
};

} // namespace olivia::ui
