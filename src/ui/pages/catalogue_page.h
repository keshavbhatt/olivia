#pragma once

#include "core/music/page.h"
#include "services/catalogue/catalogue.h"
#include "ui/music.h"

#include <QWidget>

class QPushButton;
class QToolButton;
class QVBoxLayout;

namespace olivia::ui {

class Hero;
class KeepOffline;
class SongList;

/// The page of an album, an artist or a playlist: who and what it is, its songs, and shelves of
/// what belongs to it. What the card says shows at once, the rest when it is there.
class CataloguePage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(CataloguePage)

public:
    CataloguePage(const Music& music, const core::Card& about, QWidget* parent = nullptr);
    ~CataloguePage() override;

    [[nodiscard]] const core::Card& about() const { return m_page.about; }

private:
    void load();
    void loadMore();
    void onAnswer(const services::PageAnswer& answer);
    void addActions();
    void showHero();
    void showLike();
    void showPlaying();
    void showBody(QWidget* body);
    [[nodiscard]] QWidget* makeBody();
    void addSongs(QVBoxLayout* column);
    void onPlay();
    void startRadio();
    void openMenu();
    [[nodiscard]] bool isPlayingHere() const;

    Music m_music;
    core::Page m_page;
    Hero* m_hero;
    KeepOffline* m_keep;
    QPushButton* m_play;
    /// Shuffle, or the radio of an artist.
    QPushButton* m_second;
    QToolButton* m_heart;
    QToolButton* m_more;
    QVBoxLayout* m_column;
    QWidget* m_body = nullptr;
    SongList* m_songs = nullptr;
    /// The answer is there.
    bool m_ready = false;
};

} // namespace olivia::ui
