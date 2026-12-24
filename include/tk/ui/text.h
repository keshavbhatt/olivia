// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/style.h"

#include <QFrame>
#include <QLabel>
#include <QString>

class QBoxLayout;
class QPushButton;
class QToolButton;

namespace tk::ui {

class BusyRing;
class Icon;
class ProgressLine;

/// A state said in words: the icon never stands alone.
enum class State
{
    Note,
    Warning,
    Error,
    Success,
    Busy,
};

/// `text` as a run that reads left to right whatever the line around it reads: a key
/// ("Ctrl+,"), an address. In a right-to-left window "Ctrl+," would otherwise read ",+Ctrl".
[[nodiscard]] QString leftToRightRun(const QString& text);
/// `text` as a run in the direction of its own first letter: an Arabic or Hebrew name in an
/// English window keeps its numbers in place and its "..." at its own end.
[[nodiscard]] QString ownDirectionRun(const QString& text);

/// Text for a tooltip that shows it as it is written. Tooltips guess rich text, so a station
/// name or a song title such as "<b>Hits</b>" would be drawn bold or as a link: such text comes
/// back escaped inside a paragraph that keeps its spaces and lines; text with no tag is returned
/// as it is. Use it for every tooltip that shows text from outside the app.
[[nodiscard]] QString plainTip(const QString& text);

/// A plain label in a text role and tone. Its words are shown as they are written, never read as
/// rich text, so a name from outside the app cannot bring in bold, links or pictures; for markup
/// the app wrote itself use Paragraph, or setTextFormat(Qt::RichText) on purpose.
QLabel* label(const QString& text, Role role = Role::Body, Tone tone = Tone::Text, QWidget* parent = nullptr);
/// The heading of a group of controls ("How small", "Save"): small, strong, muted, sentence case.
QLabel* sectionLabel(const QString& text, QWidget* parent = nullptr);
/// A 1 px line in the border colour, across (or down, `vertical`).
QFrame* hairline(QWidget* parent = nullptr, bool vertical = false);
/// The colour of a hairline drawn on `widget`: `borderRaised` inside a sheet, a menu, a drop-down
/// list or any other popup, `border` on the page.
[[nodiscard]] QColor hairlineColor(const QWidget* widget);

/// One line from the user (a name, a title): cut with "..." where it does not fit, with the whole
/// of it in a tooltip while it is cut. It asks for no width of its own.
class ElidedLabel : public QLabel
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ElidedLabel)

public:
    explicit ElidedLabel(const QString& text = {}, QWidget* parent = nullptr);
    ~ElidedLabel() override;

    [[nodiscard]] QSize minimumSizeHint() const override;
    /// Where the "..." goes: the end by default, the middle for file names.
    void setElideMode(Qt::TextElideMode mode);
    /// Whether the text is cut at the width the label has now.
    [[nodiscard]] bool isCut() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    [[nodiscard]] virtual QString shownText(int width) const;

private:
    Qt::TextElideMode m_mode = Qt::ElideRight;
};

/// Where something is or went: a folder icon, the path, Copy path and Show in folder. When the
/// path does not fit, the way there gives first and the last name stays whole; the whole path is
/// in the tooltip. Never wider than its container.
class PathLine : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PathLine)

public:
    explicit PathLine(const QString& path = {}, QWidget* parent = nullptr);
    ~PathLine() override;

    void setPath(const QString& path);
    [[nodiscard]] QString path() const { return m_path; }
    /// Keeps only Copy path, where the screen's main button is already Show in folder.
    void setCopyOnly(bool copyOnly);
    /// `path` as it is drawn in `width` px: one cut, made in the way there.
    [[nodiscard]] static QString fitted(const QString& path, const QFontMetrics& metrics, int width);

Q_SIGNALS:
    void copied();
    void showInFolderRequested(const QString& path);

private:
    QString m_path;
    ElidedLabel* m_label;
    QToolButton* m_copy;
    QToolButton* m_show;
};

/// Help, notes, messages: text that wraps, at a line height of 145%.
class Paragraph : public QLabel
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Paragraph)

public:
    explicit Paragraph(const QString& text = {}, QWidget* parent = nullptr);
    ~Paragraph() override;

    void setParagraph(const QString& text);
    /// The paragraph from markup the app wrote: a bold lead (<b>), a link made with inlineLink.
    /// Never text that came from a file or from the user.
    void setRichParagraph(const QString& html);
    [[nodiscard]] QString paragraph() const { return m_text; }

protected:
    void changeEvent(QEvent* event) override;

private:
    void show(const QString& html);

    QString m_text;
    bool m_rich = false;
};

/// A link inside a paragraph's markup: `text` is escaped, the colour is the theme's link colour,
/// underlined.
[[nodiscard]] QString inlineLink(const QString& href, const QString& text);

/// A number that is compared or changes in place: fixed-width digits.
class NumberLabel : public QLabel
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(NumberLabel)

public:
    explicit NumberLabel(const QString& text = {}, Role role = Role::Body, QWidget* parent = nullptr);
    ~NumberLabel() override;
};

enum class BadgeKind
{
    Neutral,
    Info,
    Success,
    Warning,
    Danger,
    Accent,
    Count, ///< a neutral pill with fixed-width digits
};

/// A state in one or two words ("Paid", "14 days overdue"). Not clickable, never a sentence.
class Badge : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Badge)

public:
    explicit Badge(const QString& text, BadgeKind kind = BadgeKind::Neutral, QWidget* parent = nullptr);
    ~Badge() override;

    void setText(const QString& text);
    void setKind(BadgeKind kind);
    [[nodiscard]] QString text() const { return m_text; }
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

    /// The same pill, drawn by a table's cells.
    [[nodiscard]] static QSize sizeFor(const QString& text, BadgeKind kind);
    static void paint(QPainter* painter, const QRectF& box, const QString& text, BadgeKind kind);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString m_text;
    BadgeKind m_kind;
};
Badge* badge(const QString& text, BadgeKind kind = BadgeKind::Neutral, QWidget* parent = nullptr);

/// The word "Pro" in a quiet box, after the name of a feature that needs a paid plan.
QWidget* proMark(QWidget* parent = nullptr);
/// A key combination as the desktop writes it ("Ctrl+K") in a box; alternatives separated by
/// ", " get a box each with "or" between.
QWidget* keyCaps(const QString& keys, QWidget* parent = nullptr);

/// An icon and words in small type: the one way a state is said beside a control. The icon sits
/// on the middle of the first line; the words wrap. It may end in one link action.
class StatusLine : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(StatusLine)

public:
    StatusLine(State state, const QString& text, const QString& action = {}, QWidget* parent = nullptr);
    ~StatusLine() override;

    void setState(State state);
    void setText(const QString& text);
    void setAction(const QString& action);
    /// Without its mark, for a remark that is not the state of anything.
    void setMarkShown(bool shown);
    /// An icon of its own in place of the state's, for a remark about a thing ("folder" beside
    /// where files are saved). The tone stays the state's; empty goes back to the state's icon.
    void setIcon(const QString& icon);
    [[nodiscard]] QString text() const { return m_text; }
    [[nodiscard]] State state() const { return m_state; }
    [[nodiscard]] QWidget* mark() const;
    [[nodiscard]] QLabel* words() const { return m_words; }

Q_SIGNALS:
    void actionTriggered();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void refresh();
    void alignWords();

    State m_state;
    QString m_text;
    QString m_action;
    bool m_markShown = true;
    QString m_ownIcon;
    Icon* m_icon;
    BusyRing* m_ring;
    QLabel* m_words;
};
StatusLine* statusLine(State state, const QString& text, const QString& action = {}, QWidget* parent = nullptr);

/// The same content in body size on a soft background, for something that concerns the whole
/// page or panel, with room for one small button, which drops under the words when the box is
/// narrow.
class NoteBox : public QFrame
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(NoteBox)

public:
    NoteBox(State state, const QString& text, const QString& action = {}, QWidget* parent = nullptr);
    ~NoteBox() override;

    void setText(const QString& text);
    /// Markup the app wrote, as Paragraph::setRichParagraph takes: its links send linkActivated.
    void setRichText(const QString& html);
    [[nodiscard]] QPushButton* actionButton() const { return m_button; }
    /// A small Dismiss button (x) at the end of the line, for a note shown once: it hides the box
    /// and sends dismissed().
    void setDismissible(bool dismissible);
    [[nodiscard]] QToolButton* dismissButton() const { return m_dismiss; }
    /// A progress line in place of the icon and the words, such as a download under way, with the
    /// box's button (Cancel) still beside it. False shows the words again.
    void setProgressShown(bool shown);
    [[nodiscard]] ProgressLine* progressLine() const { return m_progress; }
    [[nodiscard]] QLabel* words() const { return m_words; }
    [[nodiscard]] QWidget* mark() const;

Q_SIGNALS:
    void actionTriggered();
    void linkActivated(const QString& href);
    void dismissed();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void arrange();

    State m_state;
    Icon* m_icon;
    Paragraph* m_words;
    QPushButton* m_button = nullptr;
    QToolButton* m_dismiss = nullptr;
    ProgressLine* m_progress = nullptr;
    QBoxLayout* m_outer;
    QBoxLayout* m_line;
    bool m_under = false;
};

/// The icon a state is drawn with, and its tone.
[[nodiscard]] QString stateIcon(State state);
[[nodiscard]] Tone stateTone(State state);

} // namespace tk::ui
