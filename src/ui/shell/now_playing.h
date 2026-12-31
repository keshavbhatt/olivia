#pragma once

#include "ui/music.h"

#include <QWidget>

class QVBoxLayout;

namespace tk::ui {
class SegmentBox;
}

namespace olivia::ui {

class Cover;
class VisualizerView;

/// The song that plays, large: its cover, its words or the queue beside it, and the visualizer.
class NowPlaying : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(NowPlaying)

public:
    enum class Side
    {
        Song, ///< its title and artist
        Lyrics,
        Queue,
    };

    explicit NowPlaying(const Music& music, QWidget* parent = nullptr);
    ~NowPlaying() override;

    [[nodiscard]] Side side() const { return m_side; }
    void setSide(Side side);

Q_SIGNALS:
    void closeAsked();
    void fullScreenAsked();
    void sideChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    [[nodiscard]] QWidget* makeTop();
    void refresh();
    [[nodiscard]] QWidget* makeSide();
    [[nodiscard]] QWidget* makeSong();
    [[nodiscard]] QWidget* makeLyrics();
    /// The song with a line about its lyrics, unless `words` is empty, and a way on.
    [[nodiscard]] QWidget* makeWithout(const QString& words, const QString& icon, const QString& action,
                                       void (NowPlaying::*way)());
    [[nodiscard]] QWidget* makeUntimed();
    void searchLyrics();
    void lookAgain();
    void arrange();

    Music m_music;
    Side m_side;
    Cover* m_cover;
    QWidget* m_body;
    QVBoxLayout* m_column;
    QWidget* m_beside = nullptr;
    VisualizerView* m_visualizer;
};

/// Chooses how the visualizer looks; with `off`, also none at all.
[[nodiscard]] tk::ui::SegmentBox* visualizerChoice(core::Settings& settings, bool off);

} // namespace olivia::ui
