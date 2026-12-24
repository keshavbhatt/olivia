// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/buttons.h"
#include "tk/ui/text.h"

#include <QFrame>
#include <QKeySequence>
#include <QList>
#include <QPoint>
#include <QPointer>
#include <QSize>
#include <QString>

#include <functional>

class QAction;
class QHBoxLayout;
class QMenu;
class QPushButton;
class QScrollArea;
class QToolButton;
class QVBoxLayout;

namespace tk::ui {

enum class SheetWidth
{
    Small,  ///< 480: a question, a short form
    Medium, ///< 560: a form
    Large,  ///< 720: two columns, Settings
};

/// The buttons of a foot: `leading` at the left (a note, a secondary action), then Cancel when
/// asked for, then the main button at the far right, on every platform.
struct FootButtons
{
    QHBoxLayout* row;
    QPushButton* cancel; ///< nullptr without Cancel
    QPushButton* primary;
};
FootButtons footButtons(QWidget* parent, const QString& primary, const QList<QWidget*>& leading = {},
                        bool withCancel = false, Kind kind = Kind::Primary);

/// A sheet: drawn inside the window over a scrim, without system window chrome. A title row
/// with a Close button that has a name, the body, and the foot on a hairline. It closes by its
/// buttons, the Close button, Esc and a click on the scrim; Tab stays inside it; the focus
/// returns to the control that opened it. One sheet at a time. Closing deletes the sheet once
/// control is back in the event loop: read what it holds when `closed` is sent, not after.
class Sheet : public QFrame
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Sheet)

public:
    explicit Sheet(const QString& title, QWidget* parent = nullptr, SheetWidth width = SheetWidth::Small);
    ~Sheet() override;

    /// A width of the sheet's own, in px at the base text size, for content that needs it.
    void setWidthPx(int px);
    /// For a sheet whose content can grow (a web page, a preview): the user drags its edges or its
    /// corner, or fills the window with a button in the title row. It opens at `start` and gets no
    /// smaller than `least`, in px at the base text size, as far as the window has room. The part
    /// that grows needs a vertical size policy of Ignored and a stretch in the body. A click beside
    /// it does not close it, as a hand that missed the edge would.
    void setResizable(const QSize& start, const QSize& least);
    [[nodiscard]] bool fillsWindow() const { return m_fills; }
    void setFillsWindow(bool fills);

    /// Where the sheet's parts go, a group's gap apart. It scrolls when the window is too short;
    /// the title row and the foot do not.
    [[nodiscard]] QVBoxLayout* body() const { return m_body; }
    /// Scrolls the body so `part` (in it) is in view, once it is laid out: a message that just
    /// appeared under the fields is seen, not left below the fold.
    void reveal(QWidget* part);
    /// The title row, for extras between the title and the Close button.
    [[nodiscard]] QHBoxLayout* titleRow() const { return m_titleRow; }
    [[nodiscard]] QToolButton* closeButton() const { return m_close; }

    /// Cancel, then the main button named for what it does. Cancel closes the sheet; the main
    /// button is the app's to connect. A destructive sheet gives Cancel the focus.
    FootButtons setFoot(const QString& primary, Kind kind = Kind::Primary);
    /// For a sheet that only shows something: one button, Close, with an optional remark in
    /// plain words at its left.
    QPushButton* setCloseFoot(const QString& note = {});
    /// A part at the foot's far left, before its line: a link to something beside the sheet's
    /// purpose ("Credits"). Call after setting the foot.
    void addFootLead(QWidget* lead);
    /// The line at the foot's left: the reason the main button is grey, the work under way, or
    /// the error. An empty text hides it.
    void setFootLine(State state, const QString& text);
    [[nodiscard]] StatusLine* footLine() const { return m_footLine; }
    [[nodiscard]] QPushButton* primaryButton() const { return m_primary; }
    [[nodiscard]] QPushButton* cancelButton() const { return m_cancel; }

    /// Asked before Esc, the Close button or the scrim closes a sheet that holds typed work:
    /// return false to keep it open.
    void setCloseGuard(std::function<bool()> mayClose);

    /// Opens the sheet over `window`, dimming it. A sheet already open there closes.
    void open(QWidget* window);
    /// Opens the sheet in place of `under`, an open sheet that has a question to ask before it
    /// goes on (a Pro question, "Replace the file?"). `under` steps aside, still open with
    /// everything typed in it, and comes back when this one closes. If `under` is not open,
    /// this is open() over its window.
    void openOver(Sheet* under);
    /// The sheet this one stands in for while it is open, or null.
    [[nodiscard]] Sheet* under() const;
    /// Closes it, giving the focus back. `accepted` tells which signal follows.
    void finish(bool accepted);
    [[nodiscard]] bool isOpen() const { return m_scrim != nullptr; }
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

public Q_SLOTS:
    /// Closes unless the guard says no: what Esc, Close and the scrim do.
    void requestClose();

Q_SIGNALS:
    void accepted();
    void rejected();
    void closed();
    /// The user gave it another size: what to hand setResizable() and setFillsWindow() next time.
    /// `size` is the one it has when it does not fill the window.
    void resized(const QSize& size, bool fills);

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    /// Called before the sheet takes its place: it wants `wanted` px of height and the window has
    /// `room`. A sheet with a part that scrolls by itself makes that part shorter here.
    virtual void fitInto(int wanted, int room);

private:
    void ensureFoot();
    void place();
    [[nodiscard]] int heightFor(int width) const;
    [[nodiscard]] QSize room() const;
    [[nodiscard]] Qt::Edges edgesAt(const QPoint& pos) const;
    bool dragEdge(QWidget* on, QEvent* event);
    void dragTo(const QPoint& pos);
    void showFills();
    void placeGrip();

    SheetWidth m_width;
    int m_widthPx = 0;
    QSize m_placedFor;
    QVBoxLayout* m_column;
    QHBoxLayout* m_titleRow;
    QToolButton* m_close;
    QScrollArea* m_scroll;
    QWidget* m_content;
    QVBoxLayout* m_body;
    QWidget* m_foot = nullptr;
    QHBoxLayout* m_footRow = nullptr;
    StatusLine* m_footLine = nullptr;
    QPushButton* m_primary = nullptr;
    QPushButton* m_cancel = nullptr;
    QPointer<QWidget> m_scrim;
    QPointer<QWidget> m_opener;
    /// Whether the opener showed the focus ring as this opened: only then it shows it again.
    bool m_openerRing = false;
    QPointer<QWidget> m_under;
    void restoreUnder();
    std::function<bool()> m_mayClose;
    bool m_destructive = false;
    QSize m_size;
    QSize m_least;
    bool m_fills = false;
    QToolButton* m_fill = nullptr;
    QWidget* m_grip = nullptr;
    Qt::Edges m_drag;
    QPoint m_grab;
    bool m_dragged = false;
};
/// The Close button of a sheet's title row: a flat "x" named "Close", with "Close (Esc)" as its
/// tooltip.
QToolButton* sheetCloseButton(Sheet* sheet);

/// Asks before deleting for good: Cancel has the focus, and the confirming button repeats the
/// action and the count ("Delete 3 invoices"), never "OK" or "Yes".
Sheet* confirmDestructive(QWidget* window, const QString& question, const QString& detail, const QString& action,
                          std::function<void()> onConfirm);

/// What a toast confirms, in the past tense, with an optional action (Undo, Try again) and a
/// dismiss button. `State::Error` draws the failed look.
class Toast : public QFrame
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Toast)

public:
    explicit Toast(const QString& text, const QString& action = {}, State state = State::Success,
                   QWidget* parent = nullptr);
    ~Toast() override;

    [[nodiscard]] QString text() const { return m_text; }
    [[nodiscard]] QPushButton* actionButton() const { return m_action; }
    [[nodiscard]] QToolButton* dismissButton() const { return m_dismiss; }
    /// As wide as its words on one line, up to 520 px; past that the words wrap.
    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    void actionTriggered();
    void dismissed();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString m_text;
    QPushButton* m_action = nullptr;
    QToolButton* m_dismiss;
};

/// Shows a toast at the bottom centre of `window`: 4 seconds, 8 with an action, longer while the
/// pointer is over it or it has the focus. One at a time: a new one replaces the old. Not for an
/// error the user must act on, and never the only report of a long job's result.
Toast* showToast(QWidget* window, const QString& text, const QString& action = {}, std::function<void()> onAction = {},
                 State state = State::Success);

/// A bar at the foot of a window, such as a small player: toasts stand above it while it shows.
void keepToastsAbove(QWidget* bar);

/// While held, toasts for `window` wait instead of covering it, for a film playing in full screen.
/// Released, they come one after another, the last three at most, in the order they were asked.
/// showToast still returns the toast it will show.
void holdToasts(QWidget* window, bool held);
[[nodiscard]] bool areToastsHeld(const QWidget* window);

/// Opens `menu` under `button`, their right edges in line (left edges in a right-to-left
/// layout): for a menu button at the end of a bar.
void popUnder(QMenu* menu, QWidget* button);
/// Opens `menu` right above `button`, for a button at the foot of a window: their right edges in
/// line, or their left ones with Qt::AlignLeft (the other way round in a right-to-left layout).
void popOver(QMenu* menu, QWidget* button, Qt::Alignment edge = Qt::AlignRight);

/// A heading inside a menu, small and muted.
void addMenuHeading(QMenu* menu, const QString& text);
/// A menu item with its icon (every item has one) and its key shown at the right.
QAction* addMenuItem(QMenu* menu, const QString& icon, const QString& text, const QKeySequence& key = {});
/// A destructive item: last, after a separator, in the danger colour, ending in "..." when a
/// confirmation follows.
QAction* addDangerItem(QMenu* menu, const QString& icon, const QString& text, const QKeySequence& key = {});
/// The quiet Pro mark after an item's name.
void setProMark(QAction* action, bool shown);

/// A tooltip drawn in place, for a gallery: the action's name, then its key in muted type.
QWidget* tipSpecimen(const QString& text, const QString& key = {}, QWidget* parent = nullptr);
/// `part` (a sheet, a toast, a menu drawn in place) with the soft shadow floating things have.
QWidget* withShadow(QWidget* part, qreal corner, QWidget* parent = nullptr);

} // namespace tk::ui
