#pragma once

#include <QObject>
#include <QRect>
#include <QTimer>

#include <functional>

class QWidget;

namespace olivia::ui {

class Grip;

/// Moves the rows of a list by their grips: with the pointer, which shows a line where the row
/// would go, or a step at a time with the keyboard. All rows are of one height.
class RowMover : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RowMover)

public:
    struct Rows
    {
        std::function<int()> count{};
        /// Where a row is in the list, in sight or not.
        std::function<QRect(int)> rect{};
    };

    RowMover(QWidget* list, Rows rows);
    ~RowMover() override;

    void follow(Grip* grip, int index);

Q_SIGNALS:
    /// The row at `from` is to stand at `to`.
    void moved(int from, int to);
    /// The same, by the keyboard, which is to stay on it.
    void stepped(int from, int to);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void hold(int index);
    void drop(bool take);
    void follow(qreal y);
    void placeLine();
    void scrollAlong();

    QWidget* m_list;
    Rows m_rows;
    /// Where the row that is held would go.
    QWidget* m_line;
    int m_held = -1;
    int m_gap = -1;
    QTimer m_along;
};

} // namespace olivia::ui
