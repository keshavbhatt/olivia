// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/style.h"

#include <QFrame>
#include <QIcon>
#include <QKeySequence>
#include <QList>
#include <QString>
#include <QPointer>
#include <QWidget>

class QAbstractButton;
class QAction;
class QBoxLayout;
class QButtonGroup;
class QHBoxLayout;
class QLabel;
class QMenu;
class QPushButton;
class QScrollArea;
class QToolButton;
class QVBoxLayout;

#include <functional>

namespace tk::ui {

class ElidedLabel;
class Paragraph;

/// A rounded square with an icon in its middle: the app's mark in the app's colour (`brand`), or
/// a quiet tile beside the name of a thing. Not a button.
class IconTile : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(IconTile)

public:
    /// `side` in px at the base text size: 28 beside a toolbar's title, 36 in a row, 56 in About.
    IconTile(const QString& icon, int side, bool brand = false, QWidget* parent = nullptr);
    ~IconTile() override;

    void setIcon(const QString& icon);
    [[nodiscard]] QString icon() const { return m_icon; }
    /// Draws `picture` as the whole tile, such as the app's own icon; a null one gives the icon back.
    void setPicture(const QIcon& picture);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString m_icon;
    QIcon m_picture;
    bool m_brand;
};

/// The app's mark and its name, as at the top of the rail: for an app without a rail, at the
/// left end of its toolbar.
QWidget* brandMark(const QString& appName, const QString& markIcon, QWidget* parent = nullptr);
/// The same with the app's own icon as it is, for an app whose icon is a full picture.
QWidget* brandMark(const QString& appName, const QIcon& picture, QWidget* parent = nullptr);

/// A part of a window in the panel colour, beside the page colour: the side of a split view,
/// the content beside a tool's options. `edges` draws a hairline along those sides.
class Pane : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Pane)

public:
    explicit Pane(QWidget* parent = nullptr, Qt::Edges edges = {}, bool panelColour = true);
    ~Pane() override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Qt::Edges m_edges;
    bool m_panel;
};

/// A lighter shade than the page, with no outline and no shadow. A card never nests in a card:
/// inside one, group with a label and space.
class Card : public QFrame
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Card)

public:
    explicit Card(QWidget* parent = nullptr);
    ~Card() override;

    /// Where the card's parts go, padded, a group's gap apart.
    [[nodiscard]] QVBoxLayout* body() const { return m_body; }
    /// A title row, with one link at its right end ("All invoices") when `link` is given.
    QPushButton* setTitle(const QString& title, const QString& link = {});
    /// Makes the whole card a button: it changes shade under the pointer and acts on click, Enter
    /// and Space.
    void setClickable(bool clickable);
    /// A chosen card has a ring in the app colour.
    void setChosen(bool chosen);
    [[nodiscard]] bool isChosen() const { return m_chosen; }

Q_SIGNALS:
    void clicked();

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    QVBoxLayout* m_body;
    bool m_clickable = false;
    bool m_chosen = false;
    bool m_hover = false;
};
Card* card(QWidget* parent = nullptr);
/// A number card: a small name, the figure in fixed-width digits, a line of context. A figure
/// that needs `attention` is drawn in the danger colour, with the context saying why.
Card* statCard(const QString& name, const QString& figure, const QString& context, bool attention = false,
               QWidget* parent = nullptr);

enum class EmptyKind
{
    Neutral, ///< nothing here yet; a search that found nothing
    Good,    ///< nothing to do
    Failed,  ///< could not load
};

/// What an empty area shows: why it is empty, and the next step. While the area is still
/// loading it shows the ring with words instead, never the empty message.
class EmptyState : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(EmptyState)

public:
    EmptyState(const QString& icon, const QString& title, const QString& text, EmptyKind kind = EmptyKind::Neutral,
               QWidget* parent = nullptr);
    ~EmptyState() override;

    /// One primary button at most, then default buttons.
    void addAction(QPushButton* action);
    /// Shows the ring with `words` in place of the message; empty brings the message back.
    void setLoading(const QString& words);
    [[nodiscard]] QLabel* titleLabel() const { return m_title; }

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    QWidget* m_disc;
    QLabel* m_title;
    Paragraph* m_text;
    QWidget* m_actions;
    QHBoxLayout* m_actionRow;
    QWidget* m_loading = nullptr;
};

/// The page behind the content: its padding, its sections, and in the Stage mood the wash
/// behind its title.
class Page : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Page)

public:
    explicit Page(QWidget* parent = nullptr);
    ~Page() override;
    [[nodiscard]] QVBoxLayout* body() const { return m_body; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QVBoxLayout* m_body;
};

/// The head of a page: an optional Back button, the page's one title with an optional line
/// under it, and the page's actions at the right.
class PageHead : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PageHead)

public:
    explicit PageHead(const QString& title, QWidget* parent = nullptr);
    ~PageHead() override;

    void setTitle(const QString& title);
    void setSubtitle(const QString& subtitle);
    void setBack(QPushButton* back);
    void addAction(QWidget* action);

protected:
    bool event(QEvent* event) override;

private:
    void fitTitle();
    QHBoxLayout* m_row;
    QVBoxLayout* m_words = nullptr;
    ElidedLabel* m_title;
    QLabel* m_sub;
};

/// Keeps what `area` scrolls `margin()` px from its right edge, with and without the scroll bar, so
/// that nothing moves sideways when the bar comes and goes. `content` is the layout of the widget
/// that scrolls.
void keepRightMargin(QScrollArea* area, QLayout* content, std::function<int()> margin);

/// A bar of actions on the bar colour, 52 px high. Every icon button has a tooltip naming the
/// action and its key. Related buttons are grouped, with a short hairline between groups. When
/// the window is too narrow, whole groups move into a More button's menu from the right:
/// nothing is clipped and nothing overlaps.
class ToolBar : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ToolBar)

public:
    explicit ToolBar(QWidget* parent = nullptr);
    ~ToolBar() override;

    /// A flat icon button for `action` (its icon name is the action's "glyph" property): the
    /// tooltip is the action's text and shortcut. Show and hide it through the action
    /// (`setVisible`), which folding into the More menu respects.
    QToolButton* addAction(QAction* action);
    /// Any other widget: a button with words, a value between two buttons, a search field.
    void addWidget(QWidget* widget);
    /// Ends a group: a short hairline.
    void addSeparator();
    /// Pushes what follows to the right end.
    void addStretch();
    [[nodiscard]] QToolButton* moreButton() const { return m_more; }
    [[nodiscard]] QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;

private:
    struct Item
    {
        QWidget* widget = nullptr;
        QAction* action = nullptr;
        bool separator = false;
        int group = 0;
    };
    void fold();

    QHBoxLayout* m_row;
    QList<Item> m_items;
    QToolButton* m_more;
    QMenu* m_menu;
    int m_group = 0;
    bool m_folding = false;
    /// What fold() hid, and only that: a widget the app hid stays hidden.
    QList<QPointer<QWidget>> m_folded;
};
/// A QAction for a toolbar or a menu, with its Lucide icon.
QAction* action(const QString& icon, const QString& text, const QKeySequence& key = {}, QObject* parent = nullptr);

/// The app's places, on the bar colour at the window's left: the brand tile and the app's name,
/// the places, then Settings and More at the bottom, and optionally a status. Under 1100 px of
/// window it folds to icons, with the names in tooltips; it has no collapse button.
class Rail : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Rail)

public:
    Rail(const QString& appName, const QString& markIcon, QWidget* parent = nullptr);
    ~Rail() override;

    /// The app's own icon in place of the mark, for an app whose icon is a full picture.
    void setPicture(const QIcon& picture);
    /// A place, opened with Ctrl+1 to Ctrl+9 in the order they are added.
    QAbstractButton* addPlace(const QString& icon, const QString& name);
    /// Something that is not a place: Settings, More (the main menu).
    QAbstractButton* addAction(const QString& icon, const QString& name);
    /// Space between two groups of places, in place of a line.
    void addGap();
    /// Pushes what follows to the bottom.
    void addStretch();
    /// A count at a place's right end; empty removes it.
    void setCount(QAbstractButton* place, const QString& count);
    /// Plain text at the bottom: a name and a line saying where things stand. Its dot is green while
    /// all is `well`, else amber.
    void setStatus(const QString& name, const QString& line, bool well = true);
    /// Takes the status away, for a state that has nothing to say (a job turned off).
    void clearStatus();

    [[nodiscard]] int current() const;
    /// Marks a place as open; -1 marks none, for a page that is not one of them.
    void setCurrent(int index);
    [[nodiscard]] bool isFolded() const { return m_folded; }
    void setFolded(bool folded);
    /// Folds by the window's width (the default); off, the rail keeps the state it was given.
    void setAutoFold(bool autoFold);

Q_SIGNALS:
    void currentChanged(int index);
    /// Every click on a place, the current one too: a page opened from a place has the way back to
    /// it there.
    void placeClicked(int index);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void fitBrand();
    void applyFold();

    QVBoxLayout* m_column;
    QButtonGroup* m_places;
    QWidget* m_brand;
    QWidget* m_status = nullptr;
    QList<QAbstractButton*> m_buttons;
    bool m_folded = false;
    bool m_autoFold = true;
};

} // namespace tk::ui
