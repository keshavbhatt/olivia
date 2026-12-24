// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/text.h"

#include <QFrame>
#include <QIcon>
#include <QList>
#include <QMap>
#include <QPointer>
#include <QString>

#include <functional>

class QBoxLayout;
class QHBoxLayout;
class QLabel;
class QScrollArea;
class QTableView;
class QVBoxLayout;

namespace tk::ui {

class Badge;
class BusyRing;
class Icon;

/// A row of a list. Left to right: an optional drag handle, a leading icon, tile or thumbnail,
/// the name with an optional second line, then a quiet value, an amount, a badge and the row's
/// actions. Rows have no lines between them: a hover shade and room do the work.
class ListRow : public QFrame
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ListRow)

public:
    explicit ListRow(const QString& title, QWidget* parent = nullptr);
    ~ListRow() override;

    void setTitle(const QString& title);
    [[nodiscard]] QString title() const;
    /// Cuts the name in the middle so the end and the extension stay: for file names.
    void setFileName(bool fileName);
    /// A small mark right after the name, such as the Pro mark: it follows the name, however long,
    /// and the name is cut before the mark is. Null takes it away.
    void setTitleMark(QWidget* mark);
    void setLeadingIcon(const QString& icon);
    /// A 36 px tile with an icon, or one or two letters.
    void setTile(const QString& iconOrLetters);
    /// A 36 px picture in place of a tile, drawn as it is: an app's own icon.
    void setPicture(const QIcon& picture);
    /// A page thumbnail's place, with an icon until the picture is there.
    void setThumb(const QString& icon);
    /// The second line. A message (`wraps`) wraps and the row grows; anything else is cut at the
    /// end with a tooltip.
    void setNote(const QString& note, State state = State::Note, bool wraps = false);
    void setMeta(const QString& meta);
    void setAmount(const QString& amount);
    void setBadge(const QString& text, BadgeKind kind);
    /// Adds one of the row's actions at its right end: a small flat icon button, or a small
    /// button that is the way on for a row in trouble (Unlock, Try Repair).
    void addAction(QWidget* action);
    /// Shows the drag handle. Only where the order changes the result, and only with two rows or
    /// more; give the row Move up and Move down actions too, for the keyboard.
    void setGrip(bool grip);
    [[nodiscard]] QWidget* gripHandle() const;

    /// Gives the row a quiet fill of its own, for a row that stands alone as a tile.
    void setFilled(bool filled);
    /// No padding at the sides and no fill under the pointer: for rows that only show something,
    /// inside a section, their words in line with the section's (the models of Settings).
    void setFlush(bool flush);
    void setSelected(bool selected);
    [[nodiscard]] bool isSelected() const { return m_selected; }
    /// The second line says what is happening and a ring turns at the right; empty ends it.
    void setBusy(const QString& words);
    /// Draws the name and icon faint and gives the reason at the right; empty makes it usable.
    void setUnavailable(const QString& reason);
    /// Makes the whole row act on click, Enter and Space.
    void setClickable(bool clickable);

    [[nodiscard]] ElidedLabel* titleLabel() const { return m_title; }
    [[nodiscard]] QLabel* noteLabel() const { return m_note; }
    [[nodiscard]] QWidget* leading() const { return m_lead; }

    /// A row's height at least, and never less than its two lines and its tile need.
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

Q_SIGNALS:
    void clicked();

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void setLead(QWidget* lead);
    void restyle();

    QHBoxLayout* m_row;
    QVBoxLayout* m_text;
    QHBoxLayout* m_titleLine = nullptr;
    QPointer<QWidget> m_mark;
    QHBoxLayout* m_actions;
    ElidedLabel* m_title;
    QLabel* m_note = nullptr;
    QWidget* m_lead = nullptr;
    QWidget* m_grip = nullptr;
    BusyRing* m_ring;
    QLabel* m_meta;
    QLabel* m_amount;
    Badge* m_badge = nullptr;
    QString m_idleNote;
    State m_noteState = State::Note;
    bool m_noteWraps = false;
    bool m_selected = false;
    bool m_filled = false;
    bool m_flush = false;
    bool m_hover = false;
    bool m_pressed = false;
    bool m_clickable = false;
    bool m_unavailable = false;
};

/// The details of one thing, a name and its value to a line, each line on a hairline: "Length
/// 1:02:15", "Model Balanced". Small type, the names muted at the left, the values at the right,
/// cut at the end with the whole of it in a tooltip.
class DetailList : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(DetailList)

public:
    explicit DetailList(QWidget* parent = nullptr);
    ~DetailList() override;

    /// Adds a line and returns its index.
    int addRow(const QString& name, const QString& value);
    void setValue(int row, const QString& value);
    [[nodiscard]] QString value(int row) const;
    [[nodiscard]] int count() const { return static_cast<int>(m_values.size()); }
    /// Removes every line.
    void clear();

private:
    QVBoxLayout* m_column;
    QList<ElidedLabel*> m_values;
};

/// A list of any length, for a page that scrolls: it is as tall as all its rows, so the scroll
/// bar covers every one of them, but only the rows in sight exist, with a few around them. `make`
/// gives the row at an index, a ListRow or an app's own widget; all rows are as tall as the first.
/// What the user chose in a row belongs to the app, not to the row: a row out of sight is gone,
/// and made again when it comes back.
class LongList : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LongList)

public:
    explicit LongList(std::function<QWidget*(int)> make, QWidget* parent = nullptr);
    ~LongList() override;

    /// How many rows there are. Every row in sight is made again.
    void setCount(int count);
    [[nodiscard]] int count() const { return m_count; }
    /// Makes the rows in sight again: after a change to what they show.
    void refresh();
    /// The row at an index; null while it is out of sight.
    [[nodiscard]] QWidget* row(int index) const { return m_rows.value(index); }
    /// Where a row is in the list, in sight or not.
    [[nodiscard]] QRect rowRect(int index) const;
    /// Scrolls until the row is in sight.
    void reveal(int index);

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void attach();
    void dropAll();
    void measure();
    void fill();
    void chainFocus();
    [[nodiscard]] int step() const;

    std::function<QWidget*(int)> m_make;
    QMap<int, QWidget*> m_rows;
    QPointer<QScrollArea> m_area;
    int m_count = 0;
    int m_rowHeight = 0;
    bool m_filling = false;
};

/// A column for the rows of one list, a hair apart.
QVBoxLayout* listColumn(QWidget* parent = nullptr);

namespace table {
/// Extra roles a model may give a cell.
enum Role
{
    BadgeRole = Qt::UserRole + 4200, ///< int(BadgeKind): the cell's text is drawn as a badge
    MutedRole,                       ///< bool: the cell's text is drawn muted
};
} // namespace table

/// Dresses a table: no grid, small muted headings on one hairline, rows 40 px high that stand a
/// hair apart with rounded highlights, text cut at the end with a tooltip, right-aligned cells
/// in fixed-width digits, the sorted column's arrow after its heading. Takes over the header
/// and the delegate.
void styleTable(QTableView* view);

} // namespace tk::ui
