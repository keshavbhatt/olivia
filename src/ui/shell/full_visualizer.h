#pragma once

#include "ui/music.h"

#include <QTimer>
#include <QWidget>

namespace tk::ui {
class ElidedLabel;
}

namespace olivia::ui {

class Cover;

/// The visualizer over the whole screen, with the song at its foot. The buttons leave when the
/// pointer rests.
class FullVisualizer : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(FullVisualizer)

public:
    explicit FullVisualizer(const Music& music, QWidget* parent = nullptr);
    ~FullVisualizer() override;

    [[nodiscard]] bool isResting() const { return m_resting; }

Q_SIGNALS:
    void leaveAsked();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void refresh();
    void setResting(bool resting);

    Music m_music;
    Cover* m_cover;
    tk::ui::ElidedLabel* m_title;
    tk::ui::ElidedLabel* m_artist;
    /// What leaves when the pointer rests.
    QList<QWidget*> m_controls;
    QTimer m_rest;
    QPoint m_pointer;
    bool m_resting = false;
};

} // namespace olivia::ui
