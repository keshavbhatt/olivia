#pragma once

#include "core/music/page.h"
#include "ui/music.h"

#include <QWidget>

namespace tk::ui {
class ElidedLabel;
}

namespace olivia::ui {

class Cover;
class PlayButton;

/// How cards stand side by side in this width.
struct CardColumns
{
    int count;
    int side;
    int gap;
};
[[nodiscard]] CardColumns cardColumns(int width);

/// A card as a picture with its name under it. A click opens its page, or plays the song it is;
/// the button on the picture plays at once.
class CardTile : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(CardTile)

public:
    CardTile(const Music& music, const core::Card& card, QWidget* parent = nullptr);
    ~CardTile() override;

    [[nodiscard]] const core::Card& card() const { return m_card; }
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return {0, 0}; }
    [[nodiscard]] int heightAt(int width) const;

protected:
    void resizeEvent(QResizeEvent* event) override;
    /// Its picture is asked for when it first comes into sight.
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void open();
    void showPlay();

    Music m_music;
    core::Card m_card;
    Cover* m_cover;
    bool m_seen = false;
    PlayButton* m_play;
    tk::ui::ElidedLabel* m_title;
    tk::ui::ElidedLabel* m_line;
};

/// Cards side by side, as many in a row as the width has room for.
class CardGrid : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(CardGrid)

public:
    enum class Rows
    {
        One, ///< the cards that do not fit in it are left out
        All,
    };

    CardGrid(const Music& music, const QList<core::Card>& cards, Rows rows, QWidget* parent = nullptr);
    ~CardGrid() override;

    void setCards(const QList<core::Card>& cards);
    void setRows(Rows rows);
    /// Whether one row leaves some out.
    [[nodiscard]] bool isCut() const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

Q_SIGNALS:
    /// The number of cards in a row changed.
    void arranged();

protected:
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void arrange();

    Music m_music;
    Rows m_rows;
    QList<CardTile*> m_tiles;
    int m_height = 0;
};

} // namespace olivia::ui
