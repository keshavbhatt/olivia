#pragma once

#include <QAbstractButton>
#include <QTimer>
#include <QVariantAnimation>

namespace olivia::ui {

/// The round button that plays and pauses, with a ring turning around it while a song is on its
/// way.
class PlayButton : public QAbstractButton
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlayButton)

public:
    explicit PlayButton(QWidget* parent = nullptr);
    ~PlayButton() override;

    void setPlaying(bool playing);
    void setBusy(bool busy);
    /// It stops for good, as a station does, instead of pausing.
    void setStops(bool stops);
    /// `side` px across at the base text size; 40 by default.
    void setDisc(int side);
    /// Grows to its size whenever it is shown.
    void setPops(bool pops) { m_pops = pops; }
    [[nodiscard]] bool isPlaying() const { return m_playing; }
    [[nodiscard]] bool isBusy() const { return m_busy; }

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void nameIt();

    bool m_playing = false;
    bool m_stops = false;
    bool m_busy = false;
    int m_angle = 0;
    int m_disc;
    QTimer m_turning;
    bool m_pops = false;
    QVariantAnimation m_growing;
};

} // namespace olivia::ui
