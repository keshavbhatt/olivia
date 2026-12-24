// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/style.h"

#include <QKeySequence>
#include <QString>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QToolButton;

namespace tk::ui {

class StatusLine;

/// A control with its label above and its help or its error below. The label is the control's
/// buddy and its accessible name; the help, the error or the reason it is unavailable is its
/// accessible description.
class Field : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Field)

public:
    /// Wraps `control` (a QLineEdit, QPlainTextEdit or QComboBox), which it takes over.
    Field(const QString& label, QWidget* control, QWidget* parent = nullptr);
    ~Field() override;

    /// A one-line text field.
    static Field* line(const QString& label, const QString& placeholder = {}, QWidget* parent = nullptr);
    /// Several lines: grows from 2 to 6 lines, then scrolls.
    static Field* area(const QString& label, QWidget* parent = nullptr);
    /// A drop-down list, with the popup styled and long choices cut when closed.
    static Field* combo(const QString& label, const QStringList& choices = {}, QWidget* parent = nullptr);

    [[nodiscard]] QWidget* control() const { return m_control; }
    [[nodiscard]] QLineEdit* lineEdit() const;
    [[nodiscard]] QPlainTextEdit* textArea() const;
    [[nodiscard]] QComboBox* comboBox() const;
    [[nodiscard]] QLabel* labelWidget() const { return m_label; }
    [[nodiscard]] StatusLine* errorLine() const { return m_error; }
    [[nodiscard]] QLabel* helpLabel() const { return m_help; }

    void setHelp(const QString& help);
    /// Shows what is wrong and what to do under the field, and marks its edge; an empty text
    /// clears it.
    void setError(const QString& error);
    [[nodiscard]] bool hasError() const;
    /// Disables the control and says why below it; an empty reason makes it available again.
    void setUnavailable(const QString& reason);
    void setReadOnly(bool readOnly);

private:
    void describe();

    QLabel* m_label;
    QWidget* m_control;
    QLabel* m_help;
    StatusLine* m_error;
    QString m_helpText;
    QString m_reason;
};

/// An icon at the start of a line edit, inside its box.
void setLeadingIcon(QLineEdit* edit, const QString& icon);
/// A widget at the start of a line edit, inside its box, in place of an icon: a sample of the colour
/// typed in it that opens a list of others. Null takes it away.
void setLeadingWidget(QLineEdit* edit, QWidget* widget);
/// A widget at the end of a line edit, inside its box: a unit, a key cap, a flat icon button made
/// with fieldButton. An earlier one is removed. The text never runs under it.
void setTrailingWidget(QLineEdit* edit, QWidget* widget);
/// A flat icon button sized to sit inside a field (show password, clear, browse).
QToolButton* fieldButton(const QString& icon, const QString& tooltip, const QKeySequence& key = {});
/// A unit after a number ("MB"), in muted type at the end of the field; the digits are fixed-width.
void setUnit(QLineEdit* edit, const QString& unit);
/// Keeps the start of a text too long for its field in view while the field is not being typed
/// in, with the whole of it in a tooltip.
void showStartWhenIdle(QLineEdit* edit);

/// The magnifier at the start of a search field.
void addSearchIcon(QLineEdit* field);
/// A search field: the magnifier, a placeholder that says what it searches, its shortcut as a key
/// cap while it is empty, and a Clear button once there is text. Esc clears first.
QLineEdit* searchField(const QString& placeholder, const QKeySequence& key = {}, QWidget* parent = nullptr);

/// Draws a drop-down's open list as a menu: rounded, rows with room, the current choice ticked,
/// every choice whole, wider than the box if it must be.
void styleComboPopup(QComboBox* combo);
/// The quiet Pro mark after a choice of the open list, for one that needs a paid plan.
void setProMark(QComboBox* list, int index, bool shown);
/// Lets `list` be narrower than its longest choice (shown whole when the list opens), with the
/// current choice in a tooltip: for lists in a side panel of fixed width.
void fitToPanel(QComboBox* list);

} // namespace tk::ui
