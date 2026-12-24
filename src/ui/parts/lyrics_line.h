#pragma once

#include "ui/music.h"

#include <QWidget>

namespace olivia::ui {

/// The line of the lyrics that is sung now, on at most two lines of its own; why there is none
/// otherwise.
class LyricsLine : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LyricsLine)

public:
    explicit LyricsLine(const Music& music, QWidget* parent = nullptr);
    ~LyricsLine() override;

    [[nodiscard]] const QString& words() const { return m_words; }

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return {0, sizeHint().height()}; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void look();
    void refresh();

    Music m_music;
    QString m_words;
    /// They are of the song, not about it.
    bool m_sung = false;
};

} // namespace olivia::ui
