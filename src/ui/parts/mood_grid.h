#pragma once

#include "core/music/page.h"
#include "ui/music.h"

#include <QAbstractButton>
#include <QWidget>

namespace olivia::ui {

/// A mood or a genre: its name on a colour of its own.
class MoodTile : public QAbstractButton
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MoodTile)

public:
    MoodTile(const QString& name, double hue, QWidget* parent = nullptr);
    ~MoodTile() override;

    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    double m_hue;
};

/// Moods side by side, in line with the cards above and under them. A click opens the page of
/// one.
class MoodGrid : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MoodGrid)

public:
    /// `rows` at most, or all of them when it is 0.
    MoodGrid(const Music& music, const QList<core::Card>& moods, int rows = 0, QWidget* parent = nullptr);
    ~MoodGrid() override;

    void setMoods(const QList<core::Card>& moods);

    [[nodiscard]] QSize sizeHint() const override { return {0, m_height}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void arrange();

    Music m_music;
    int m_rows;
    int m_height = 0;
    QList<core::Card> m_moods;
    QList<MoodTile*> m_tiles;
};

} // namespace olivia::ui
