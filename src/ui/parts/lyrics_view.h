#pragma once

#include "core/music/lyrics.h"

#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>

namespace olivia::services {
class Player;
}

namespace olivia::ui {

/// Lyrics with times: the line that is sung stands bright in the middle and the others move past
/// it. The wheel looks around in them, a click goes to where a line is sung.
class LyricsView : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LyricsView)

public:
    explicit LyricsView(services::Player& player, QWidget* parent = nullptr);
    ~LyricsView() override;

    void setLyrics(const core::Lyrics& lyrics);
    /// The line that is sung, or -1.
    [[nodiscard]] qsizetype current() const { return m_current; }
    /// Where a line stands now.
    [[nodiscard]] QRect boxOf(qsizetype line) const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    void measure();
    void follow();
    void moveTo(int top);
    void setTop(int top);
    /// How far the lines are moved up with this one in the middle.
    [[nodiscard]] int topFor(qsizetype line) const;
    [[nodiscard]] qsizetype lineUnder(const QPoint& point) const;

    services::Player& m_player;
    core::Lyrics m_lyrics;
    /// Where each line begins and how tall it is, from the top of the first one.
    QList<std::pair<int, int>> m_places;
    qsizetype m_current = -1;
    qsizetype m_under = -1;
    int m_top = 0;
    QVariantAnimation m_moving;
    /// Runs while the listener looks around; the lines follow the song again after it.
    QTimer m_looking;
};

} // namespace olivia::ui
