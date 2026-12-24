// SPDX-License-Identifier: MIT
#include "sections.h"

#include "layouts.h"

#include "tk/ui/ui.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QScrollArea>
#include <QTimer>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QUrl>
#include <QMimeData>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QStandardItemModel>
#include <QStyle>
#include <QTableView>
#include <QToolButton>
#include <QToolTip>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

using namespace Qt::StringLiterals;
using namespace tk::ui;

namespace gallery {

namespace {

// A specimen further down the page is scrolled to before it opens: a popup opens from where it is.
void scrollIntoView(QWidget* widget)
{
    for (QWidget* up = widget->parentWidget(); up != nullptr; up = up->parentWidget()) {
        if (auto* area = qobject_cast<QScrollArea*>(up)) {
            area->ensureWidgetVisible(widget, 0, scaled(120));
            return;
        }
    }
}

} // namespace

void openOverlay(QWidget* window, const QString& which);

namespace {

struct Spec
{
    QString caption;
    QWidget* part;
    bool stretch = false;
    bool two = false;
};

// Columns as many as fit at a least width, each specimen in the next free cell.
class SpecLayout : public QLayout
{
public:
    // `least`: the least width of a column, asked for each time so it follows the text size.
    SpecLayout(QWidget* parent, std::function<int()> least)
        : QLayout(parent)
        , m_least(std::move(least))
    {
        setContentsMargins(0, 0, 0, 0);
    }
    ~SpecLayout() override { qDeleteAll(m_items); }

    void addSpec(QWidget* cell, bool two)
    {
        addWidget(cell);
        m_two.append(two);
    }

    void addItem(QLayoutItem* item) override { m_items.append(item); }
    [[nodiscard]] int count() const override { return static_cast<int>(m_items.size()); }
    [[nodiscard]] QLayoutItem* itemAt(int index) const override { return m_items.value(index); }
    QLayoutItem* takeAt(int index) override
    {
        return index >= 0 && index < m_items.size() ? m_items.takeAt(index) : nullptr;
    }
    [[nodiscard]] bool hasHeightForWidth() const override { return true; }
    [[nodiscard]] int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), false); }
    [[nodiscard]] QSize sizeHint() const override { return {3 * m_least(), heightForWidth(3 * m_least())}; }
    [[nodiscard]] QSize minimumSize() const override
    {
        int width = m_least();
        for (const QLayoutItem* item : m_items) {
            width = std::max(width, item->minimumSize().width());
        }
        return {width, 0};
    }
    void setGeometry(const QRect& rect) override
    {
        QLayout::setGeometry(rect);
        arrange(rect, true);
    }

private:
    int arrange(const QRect& rect, bool apply) const
    {
        const int across = gap::sections();
        const int down = scaled(20);
        const int columns = std::max(1, (rect.width() + across) / (m_least() + across));
        const int column = (rect.width() - ((columns - 1) * across)) / columns;
        int y = rect.top();
        int at = 0;
        int rowHeight = 0;
        QList<std::pair<QLayoutItem*, QRect>> row;
        const auto flush = [&] {
            if (apply) {
                for (const auto& [item, box] : std::as_const(row)) {
                    item->setGeometry(box);
                }
            }
            row.clear();
            y += rowHeight + down;
            rowHeight = 0;
            at = 0;
        };
        for (qsizetype i = 0; i < m_items.size(); ++i) {
            QLayoutItem* item = m_items.at(i);
            if (item->isEmpty()) {
                continue;
            }
            const int span = std::min(columns, m_two.value(i) ? 2 : 1);
            if (at + span > columns) {
                flush();
            }
            const int width = (span * column) + ((span - 1) * across);
            const int height = item->hasHeightForWidth() ? item->heightForWidth(width) : item->sizeHint().height();
            row.append({item, QRect(rect.left() + (at * (column + across)), y, width, height)});
            rowHeight = std::max(rowHeight, height);
            at += span;
        }
        if (!row.isEmpty()) {
            flush();
        }
        return std::max(0, y - down - rect.top());
    }

    QList<QLayoutItem*> m_items;
    QList<bool> m_two;
    std::function<int()> m_least;
};

// The area specimens are shown on: the page colour, or the card colour.
class Stage : public QWidget
{
public:
    explicit Stage(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(u"stage"_s);
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(tokens().bg);
        p.drawRoundedRect(rect(), 12, 12);
    }
};

void pressed(QAbstractButton* button)
{
    QObject::connect(button, &QAbstractButton::clicked, button, [button] {
        const QString name = button->text().isEmpty() ? button->toolTip() : button->text();
        showToast(button->window(), u"\"%1\" was pressed"_s.arg(name));
    });
}

QPushButton* btn(const QString& text, Kind kind = Kind::Default, const QString& icon = {}, const QString& state = {},
                 Size size = Size::Default)
{
    QPushButton* b = button(text, kind, size, icon);
    pressed(b);
    if (state == u"focus") {
        pinFocusRing(b);
    } else if (state == u"disabled") {
        b->setEnabled(false);
    } else if (!state.isEmpty()) {
        b->setProperty("kstate", state);
    }
    return b;
}

QToolButton* iconBtn(const QString& icon, const QString& tip, const QKeySequence& key = {}, Kind kind = Kind::Flat,
                     Size size = Size::Default)
{
    QToolButton* b = iconButton(icon, tip, key, kind, size);
    pressed(b);
    return b;
}

QWidget* column(const QList<QWidget*>& parts, int spacing = -1)
{
    auto* holder = new QWidget;
    auto* box = new QVBoxLayout(holder);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(spacing < 0 ? gap::related() : spacing);
    for (QWidget* part : parts) {
        const bool fills = part->sizePolicy().horizontalPolicy() == QSizePolicy::Expanding ||
                           part->sizePolicy().horizontalPolicy() == QSizePolicy::MinimumExpanding ||
                           part->hasHeightForWidth() || qobject_cast<Field*>(part) != nullptr ||
                           (part->layout() != nullptr && part->layout()->hasHeightForWidth());
        box->addWidget(part, 0, fills ? Qt::Alignment() : Qt::AlignLeft);
    }
    return holder;
}

QWidget* rowOf(const QList<QWidget*>& parts)
{
    auto* holder = new QWidget;
    auto* flow = new FlowLayout(holder);
    for (QWidget* part : parts) {
        flow->addWidget(part);
    }
    return holder;
}

// Holds a part at a width of its own, however wide the cell is.
class Boxed : public QWidget
{
public:
    Boxed(QWidget* part, int width)
        : m_part(part)
        , m_width(width)
    {
        part->setParent(this);
        QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }

    [[nodiscard]] bool hasHeightForWidth() const override { return true; }
    [[nodiscard]] int heightForWidth(int width) const override
    {
        const int given = std::min(width, wanted());
        return m_part->hasHeightForWidth() ? m_part->heightForWidth(given) : m_part->sizeHint().height();
    }
    [[nodiscard]] QSize sizeHint() const override { return {wanted(), heightForWidth(wanted())}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {m_part->minimumSizeHint().width(), 0}; }

protected:
    void resizeEvent(QResizeEvent* /*event*/) override { place(); }
    bool event(QEvent* event) override
    {
        // The part asks for another size: pass it on, since no layout does.
        if (event->type() == QEvent::LayoutRequest) {
            updateGeometry();
            place();
        }
        return QWidget::event(event);
    }

private:
    void place()
    {
        const int given = std::min(width(), wanted());
        m_part->setGeometry(0, 0, given, heightForWidth(given));
    }

    // The width asked for, or the part's own where none was.
    [[nodiscard]] int wanted() const { return m_width > 0 ? scaled(m_width) : m_part->sizeHint().width(); }

    QWidget* m_part;
    int m_width;
};

QWidget* boxed(QWidget* part, int width)
{
    return new Boxed(part, width);
}

// Lays its parts side by side, or one under the other when there is no room.
class BesideOrUnder : public QWidget
{
public:
    BesideOrUnder(QWidget* first, QWidget* second, int roomForBoth)
        : m_box(new QBoxLayout(QBoxLayout::LeftToRight, this))
        , m_room(roomForBoth)
    {
        m_box->setContentsMargins(0, 0, 0, 0);
        m_box->setSpacing(gap::sections());
        m_box->addWidget(first, 0, Qt::AlignTop | Qt::AlignLeft);
        m_box->addWidget(second, 1, Qt::AlignTop);
    }

    [[nodiscard]] QSize minimumSizeHint() const override { return {scaled(300), QWidget::minimumSizeHint().height()}; }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        const QBoxLayout::Direction wanted = width() >= scaled(m_room) ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
        if (m_box->direction() != wanted) {
            m_box->setDirection(wanted);
        }
    }

private:
    QBoxLayout* m_box;
    int m_room;
};

QWidget* specs(const QList<Spec>& items, bool wide = true)
{
    auto* stage = new Stage;
    auto* outer = new QVBoxLayout(stage);
    outer->setContentsMargins(pad::sheet(), pad::sheet(), pad::sheet(), pad::sheet());
    auto* grid = new SpecLayout(nullptr, [wide] { return scaled(wide ? 300 : 190); });
    outer->addLayout(grid);
    for (const Spec& spec : items) {
        auto* cell = new QWidget(stage);
        auto* box = new QVBoxLayout(cell);
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(gap::related());
        auto* caption = label(spec.caption, Role::Small, Tone::Faint, cell);
        caption->setWordWrap(true);
        box->addWidget(caption);
        const bool fills = spec.stretch || spec.part->hasHeightForWidth() ||
                           (spec.part->layout() != nullptr && spec.part->layout()->hasHeightForWidth());
        box->addWidget(spec.part, 0, fills ? Qt::Alignment() : Qt::AlignLeft);
        box->addStretch(1);
        grid->addSpec(cell, spec.two);
    }
    return stage;
}

QWidget* staged(QWidget* part, const QString& caption = {})
{
    auto* stage = new Stage;
    auto* outer = new QVBoxLayout(stage);
    outer->setContentsMargins(pad::sheet(), pad::sheet(), pad::sheet(), pad::sheet());
    outer->setSpacing(gap::items());
    if (!caption.isEmpty()) {
        auto* words = label(caption, Role::Small, Tone::Faint, stage);
        words->setWordWrap(true);
        outer->addWidget(words);
    }
    outer->addWidget(part);
    return stage;
}

QWidget* stacked(const QList<QWidget*>& parts)
{
    auto* holder = new QWidget;
    auto* box = new QVBoxLayout(holder);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(gap::groups());
    for (QWidget* part : parts) {
        box->addWidget(part);
    }
    return holder;
}

QList<Spec> states(const QString& text, Kind kind, const QString& icon)
{
    return {{u"Normal"_s, btn(text, kind, icon)},
            {u"Hover"_s, btn(text, kind, icon, u"hover"_s)},
            {u"Pressed"_s, btn(text, kind, icon, u"pressed"_s)},
            {u"Keyboard focus"_s, btn(text, kind, icon, u"focus"_s)}};
}

void freeze(QWidget* control, const QString& state)
{
    control->setProperty("kstate", state);
    control->style()->unpolish(control);
    control->style()->polish(control);
}

Field* lineField(const QString& name, const QString& placeholder, const QString& value = {}, const QString& state = {})
{
    Field* field = Field::line(name, placeholder);
    field->lineEdit()->setText(value);
    field->lineEdit()->setCursorPosition(0);
    if (!state.isEmpty()) {
        freeze(field->lineEdit(), state);
    }
    return field;
}

// The choice that changes the originals stands apart, after a separator.
Field* saveCombo()
{
    Field* field = Field::combo(u"Save"_s, {u"Next to each original"_s, u"In one folder..."_s, u"Replace the originals"_s});
    field->comboBox()->insertSeparator(2);
    return field;
}

// A menu drawn in place, for looking at.
QMenu* inlineMenu()
{
    auto* menu = new QMenu;
    menu->setWindowFlags(Qt::Widget);
    menu->setAttribute(Qt::WA_TransparentForMouseEvents);
    menu->setFocusPolicy(Qt::NoFocus);
    return menu;
}

// An open drop-down's list drawn in place, right under `field` and as wide as it, as the real
// list opens. It keeps its hairline edge and leaves out the shadow, which would need room outside
// the specimen; the real list, opened from the field, has it.
class ListInPlace : public QWidget
{
public:
    ListInPlace(QMenu* list, QWidget* field)
        : m_list(list)
        , m_field(field)
    {
        list->setParent(this);
        field->installEventFilter(this);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

    [[nodiscard]] QSize sizeHint() const override { return {m_field->width(), m_list->sizeHint().height()}; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == m_field && event->type() == QEvent::Resize) {
            m_list->setMinimumWidth(m_field->width());
            m_list->setGeometry(0, 0, m_field->width(), m_list->sizeHint().height());
            updateGeometry();
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    QMenu* m_list;
    QWidget* m_field;
};

QWidget* listCard(const QList<ListRow*>& rows)
{
    auto* holder = new QWidget;
    QVBoxLayout* column = listColumn(holder);
    for (ListRow* row : rows) {
        column->addWidget(row);
    }
    return holder;
}

ListRow* row(const QString& title, const QString& note = {}, const QString& icon = {})
{
    auto* r = new ListRow(title);
    if (!icon.isEmpty()) {
        r->setLeadingIcon(icon);
    }
    if (!note.isEmpty()) {
        r->setNote(note);
    }
    return r;
}

// ---- the sections ----

QWidget* copySplit()
{
    const SplitButton split = splitButton(u"Copy text"_s, u"copy"_s, u"More ways to copy"_s);
    split.main->setToolTip(tipWithKeys(u"Copy all the text"_s, u"Ctrl+Shift+C"_s));
    addMenuItem(split.menu, u"copy"_s, u"Copy text"_s, QKeySequence(u"Ctrl+Shift+C"_s));
    addMenuItem(split.menu, u"clock"_s, u"Copy text with times"_s);
    QObject::connect(split.main, &QPushButton::clicked, split.widget,
                     [w = split.widget] { showToast(w->window(), u"Text copied"_s); });
    return split.widget;
}

QWidget* buttons()
{
    QList<Spec> main = states(u"Save invoice"_s, Kind::Primary, {});
    QPushButton* saving = btn(u"Save invoice"_s, Kind::Primary);
    setBusy(saving, u"Saving..."_s);
    main.append({u"Busy"_s, saving});
    auto* holder = new QWidget;
    const MainButton grey = mainButton(u"Save invoice"_s, holder);
    auto* greyBox = new QVBoxLayout(holder);
    greyBox->setContentsMargins(0, 0, 0, 0);
    greyBox->setSpacing(gap::related());
    greyBox->addWidget(grey.button, 0, Qt::AlignLeft);
    greyBox->addWidget(grey.reason);
    setUnavailable(grey, u"Add a customer to save."_s);
    main.append({u"Disabled, with its reason"_s, holder, true});

    QList<Spec> plain = states(u"Add files"_s, Kind::Default, u"plus"_s);
    QPushButton* reading = btn(u"Add files"_s);
    setBusy(reading, u"Reading..."_s);
    plain.append({u"Busy"_s, reading});
    plain.append({u"Disabled"_s, btn(u"Add files"_s, Kind::Default, u"plus"_s, u"disabled"_s)});

    QPushButton* exports = btn(u"Export"_s);
    setOpensMenu(exports);
    auto* exportMenu = new QMenu(exports);
    addMenuItem(exportMenu, u"file-text"_s, u"Export as PDF"_s);
    tk::ui::setProMark(addMenuItem(exportMenu, u"layers"_s, u"Export as spreadsheet"_s), true);
    QObject::connect(exports, &QPushButton::clicked, exportMenu, [exports, exportMenu] {
        exportMenu->popup(exports->mapToGlobal(QPoint(0, exports->height() + 2)));
    });
    QPushButton* pro = btn(u"Batch rename"_s);
    setProMark(pro, true);
    const QList<Spec> others = {
        {u"Flat"_s, btn(u"All tools"_s, Kind::Flat, u"arrow-left"_s)},
        {u"Flat, hover"_s, btn(u"All tools"_s, Kind::Flat, u"arrow-left"_s, u"hover"_s)},
        {u"Link"_s, btn(u"Open reports"_s, Kind::Link)},
        {u"Link, hover"_s, btn(u"Open reports"_s, Kind::Link, {}, u"hover"_s)},
        {u"Destructive (only in a confirmation)"_s, btn(u"Delete 3 invoices"_s, Kind::Destructive)},
        {u"Icon only: always a tooltip"_s,
         rowOf({iconBtn(u"copy"_s, u"Copy path"_s, {}, Kind::Default), iconBtn(u"x"_s, u"Close"_s),
                tipSpecimen(u"Copy path"_s, u"Ctrl+Shift+C"_s)})},
        {u"Small, default, large"_s,
         rowOf({btn(u"Unlock"_s, Kind::Default, {}, {}, Size::Small), btn(u"Unlock"_s),
                btn(u"Compress 2 files"_s, Kind::Primary, {}, {}, Size::Large)})},
        {u"Opens a menu"_s, exports},
        {u"Long label: the button grows, never cuts"_s, btn(u"Save as PDF and send to Brightside Bakery"_s, Kind::Primary),
         false, true},
        {u"Pro feature: quiet mark, works like any button"_s, pro},
        {u"Split: the usual way at a click, other ways in the menu"_s, copySplit()},
    };
    return stacked({specs(main, false), specs(plain, false), specs(others)});
}

QWidget* fields()
{
    Field* error = lineField(u"Due date"_s, {}, u"31/02/2027"_s);
    error->setError(u"February has no 31st. Pick a date."_s);
    Field* off = lineField(u"Tax number"_s, u"Not used"_s);
    off->setUnavailable(u"Turn on tax in Settings to use this."_s);
    Field* readOnly = lineField(u"Invoice number"_s, {}, u"INV-0025"_s);
    readOnly->setReadOnly(true);
    readOnly->setHelp(u"Numbered when issued."_s);
    Field* tooLong =
        lineField(u"Customer"_s, {}, u"The Honourable Company of Master Bakers and Confectioners of Northwind"_s);
    showStartWhenIdle(tooLong->lineEdit());
    Field* unit = lineField(u"Each file under"_s, {}, u"2"_s);
    setUnit(unit->lineEdit(), u"MB"_s);
    Field* password = lineField(u"Password"_s, {}, u"correcth"_s);
    password->lineEdit()->setEchoMode(QLineEdit::Password);
    setLeadingIcon(password->lineEdit(), u"key-round"_s);
    QToolButton* eye = fieldButton(u"eye"_s, u"Show password"_s);
    eye->setCheckable(true);
    QObject::connect(eye, &QToolButton::toggled, password->lineEdit(), [edit = password->lineEdit()](bool shown) {
        edit->setEchoMode(shown ? QLineEdit::Normal : QLineEdit::Password);
    });
    setTrailingWidget(password->lineEdit(), eye);
    Field* area = Field::area(u"Note on the invoice"_s);
    area->textArea()->setPlainText(u"Thank you for your order. Payment within 14 days by bank transfer."_s);
    Field* help = lineField(u"Email"_s, u"name@example.com"_s);
    help->setHelp(u"Used only on the invoices you send."_s);
    Field* colour = lineField(u"Colour"_s, {}, u"#2a9d8f"_s);
    setLeadingWidget(colour->lineEdit(), fieldButton(u"palette"_s, u"Choose a colour"_s));
    auto* count = new QSpinBox;
    count->setRange(20, 80);
    count->setValue(42);
    Field* number = new Field(u"Characters per line"_s, count);
    number->setHelp(u"Longer lines are wrapped."_s);
    return specs({
        {u"Empty"_s, lineField(u"Customer"_s, u"Name or company"_s), true},
        {u"Hover"_s, lineField(u"Customer"_s, u"Name or company"_s, {}, u"hover"_s), true},
        {u"Focus"_s, lineField(u"Customer"_s, {}, u"Brightside"_s, u"focus"_s), true},
        {u"Filled"_s, lineField(u"Customer"_s, {}, u"Brightside Bakery"_s), true},
        {u"Error"_s, error, true},
        {u"Disabled, with its reason"_s, off, true},
        {u"Read-only"_s, readOnly, true},
        {u"Too long: cut at the end, whole text in the tooltip"_s, tooLong, true},
        {u"Number with a unit"_s, boxed(unit, 140)},
        {u"With a button at its start"_s, colour, true},
        {u"Password"_s, password, true},
        {u"Several lines: grows, then scrolls"_s, area, true},
        {u"With help"_s, help, true},
        {u"Number box: typed, or a step at a time"_s, boxed(number, 160)},
    });
}

QWidget* dropDowns()
{
    Field* focus = saveCombo();
    freeze(focus->comboBox(), u"focus"_s);
    Field* off = saveCombo();
    off->comboBox()->setEnabled(false);
    Field* open = saveCombo();
    freeze(open->comboBox(), u"focus"_s);
    QMenu* list = inlineMenu();
    list->setProperty("kShadow", false);
    QAction* current = list->addAction(u"Next to each original"_s);
    current->setCheckable(true);
    current->setChecked(true);
    QAction* under = list->addAction(u"In one folder..."_s);
    list->addSeparator();
    list->addAction(u"Replace the originals"_s);
    list->setActiveAction(under);
    return specs({
        {u"Closed"_s, saveCombo(), true},
        {u"Focus"_s, focus, true},
        {u"Disabled"_s, off, true},
        {u"Open"_s, column({open, new ListInPlace(list, open->comboBox())}, scaled(2)), true},
    });
}

QWidget* sliders()
{
    const auto plain = [](int value) {
        auto* slider = new LineSlider(u"Volume"_s);
        slider->setRange(0, 100);
        slider->setValue(value);
        return slider;
    };
    auto* focus = plain(40);
    pinFocusRing(focus);
    auto* off = plain(40);
    off->setEnabled(false);
    auto* hue = new LineSlider(u"Hue"_s);
    hue->setRange(0, 359);
    hue->setValue(200);
    QGradientStops wheel;
    for (int step = 0; step <= 6; ++step) {
        wheel.append({step / 6.0, QColor::fromHsv((step * 60) % 360, 255, 255)});
    }
    hue->setPaint(wheel, QColor::fromHsv(200, 255, 255));
    auto* opacity = new LineSlider(u"Opacity"_s);
    opacity->setRange(0, 255);
    opacity->setValue(180);
    const QColor teal(0x2A, 0x9D, 0x8F);
    opacity->setPaint({{0.0, QColor(0x2A, 0x9D, 0x8F, 0)}, {1.0, teal}}, teal);
    return specs({
        {u"A value"_s, boxed(plain(40), 230)},
        {u"At its lowest"_s, boxed(plain(0), 230)},
        {u"At its highest"_s, boxed(plain(100), 230)},
        {u"Focus"_s, boxed(focus, 230)},
        {u"Disabled"_s, boxed(off, 230)},
        {u"Painted with what it gives"_s, boxed(hue, 230)},
        {u"Painted, see-through at one end"_s, boxed(opacity, 230)},
    });
}

QWidget* choices()
{
    auto* hover = new SegmentBox({u"Pick a level"_s, u"Under a size"_s}, 0);
    hover->segment(1)->setProperty("kstate", u"hover"_s);
    auto* small = new SegmentBox({u"Grid"_s, u"List"_s}, 1, nullptr, nullptr, SegmentFit::Content,
                                 {u"layout-grid"_s, u"list"_s});
    small->setSmall(true);
    auto* paid = new SegmentBox({u"Fast"_s, u"Balanced"_s, u"Accurate"_s}, 1);
    setProMark(paid->segment(2), true);
    auto* paidChosen = new SegmentBox({u"Fast"_s, u"Balanced"_s, u"Accurate"_s}, 2);
    setProMark(paidChosen->segment(2), true);
    auto* off = new SegmentBox({u"kB"_s, u"MB"_s}, 1);
    off->setEnabled(false);

    auto* on = new Switch(u"Start with the computer"_s);
    on->setChecked(true);
    auto* focus = new Switch(u"Start with the computer"_s);
    focus->setChecked(true);
    pinFocusRing(focus);
    auto* second = new Switch(u"Check spelling"_s, u"Underlines words as you type."_s);
    second->setChecked(true);
    auto* tray = new Switch(u"Keep in the tray"_s, u"This desktop has no tray."_s);
    tray->setEnabled(false);

    const auto check = [](const QString& text, Qt::CheckState state, const QString& frozen = {}) {
        auto* box = new QCheckBox(text);
        box->setTristate(state == Qt::PartiallyChecked);
        box->setCheckState(state);
        if (frozen == u"focus") {
            pinFocusRing(box);
        } else if (frozen == u"disabled") {
            box->setEnabled(false);
        } else if (!frozen.isEmpty()) {
            box->setProperty("kstate", frozen);
        }
        return box;
    };
    auto* group = new QButtonGroup(off);
    const auto radio = [group](const QString& text, const QString& note, bool checked, bool enabled = true) {
        auto* option = new QRadioButton(text);
        group->addButton(option);
        option->setChecked(checked);
        QWidget* both = withNote(option, note);
        option->setEnabled(enabled);
        return both;
    };
    return specs({
        {u"Segments"_s, new SegmentBox({u"Pick a level"_s, u"Under a size"_s}, 0)},
        {u"Hover on the other"_s, hover},
        {u"Small, with icons"_s, small},
        {u"A choice that needs Pro"_s, paid},
        {u"The Pro choice, chosen: the mark follows the label"_s, paidChosen},
        {u"Disabled"_s, off},
        {u"Switch off"_s, boxed(new Switch(u"Start with the computer"_s), 230)},
        {u"Switch on"_s, boxed(on, 230)},
        {u"Focus"_s, boxed(focus, 230)},
        {u"With a second line"_s, boxed(second, 230)},
        {u"Disabled, with its reason"_s, boxed(tray, 230)},
        {u"Check boxes"_s,
         column({check(u"Add \"(compressed)\" to the name"_s, Qt::Checked), check(u"Open the folder when done"_s, Qt::Unchecked),
                 check(u"Open the folder when done"_s, Qt::Unchecked, u"hover"_s),
                 check(u"Keep bookmarks"_s, Qt::Checked, u"focus"_s), check(u"Keep form fields"_s, Qt::Checked, u"disabled"_s)})},
        {u"Select all: three states"_s,
         column({check(u"Select all"_s, Qt::Unchecked), check(u"3 of 12 selected"_s, Qt::PartiallyChecked),
                 check(u"12 of 12 selected"_s, Qt::Checked)})},
        {u"Radio, with a second line"_s,
         column({radio(u"Lossless"_s, u"Same quality; only removes waste."_s, false),
                 radio(u"Balanced"_s, u"Images at 150 dpi: sharp on screen and paper."_s, true),
                 radio(u"Strong"_s, u"Not for files that are already small."_s, false, false)}),
         true},
    });
}

QWidget* listRows()
{
    ListRow* normal = row(u"INV-0024"_s, u"Brightside Bakery"_s, u"file-text"_s);
    normal->setAmount(u"$1,350.00"_s);
    ListRow* hover = row(u"INV-0023"_s, u"Northwind Florist"_s, u"file-text"_s);
    hover->setAmount(u"$1,220.40"_s);
    hover->setProperty("kstate", u"hover"_s);
    hover->addAction(iconBtn(u"ellipsis"_s, u"More actions"_s, {}, Kind::Flat, Size::Small));
    ListRow* selected = row(u"INV-0022"_s, u"Lindqvist Dental"_s, u"file-text"_s);
    selected->setAmount(u"$1,814.40"_s);
    selected->setSelected(true);
    ListRow* down = row(u"INV-0021"_s, u"Kestrel Print Shop"_s, u"file-text"_s);
    down->setAmount(u"$2,916.00"_s);
    down->setProperty("kstate", u"pressed"_s);

    auto* busy = new ListRow(u"Scan 0042.pdf"_s);
    busy->setThumb(u"file-text"_s);
    busy->setBusy(u"Reading page 3 of 23..."_s);
    auto* locked = new ListRow(u"Bank statement Nov.pdf"_s);
    locked->setThumb(u"lock"_s);
    locked->setNote(u"Locked with a password. Skipped unless you unlock it."_s, State::Warning, true);
    locked->addAction(btn(u"Unlock"_s, Kind::Default, {}, {}, Size::Small));
    auto* damaged = new ListRow(u"Old contract.pdf"_s);
    damaged->setThumb(u"circle-alert"_s);
    damaged->setNote(u"This file is damaged and cannot be read."_s, State::Error, true);
    damaged->addAction(btn(u"Try Repair"_s, Kind::Default, {}, {}, Size::Small));
    auto* tooLong = new ListRow(
        u"Minutes of the annual general meeting of the residents association, final signed copy.pdf"_s);
    tooLong->setThumb(u"file-text"_s);
    tooLong->setNote(u"4 pages · 310 kB · Documents › Association › 2026 › Signed"_s);
    tooLong->setMeta(u"Yesterday"_s);

    ListRow* customers = row(u"Customers"_s, {}, u"users"_s);
    customers->setMeta(u"128"_s);
    ListRow* offline = row(u"Not available offline"_s, {}, u"package"_s);
    offline->setUnavailable(u"Needs the internet"_s);

    const auto ordered = [](const QString& title, const QString& pages) {
        auto* r = new ListRow(title);
        r->setGrip(true);
        r->setThumb(u"file-text"_s);
        r->setNote(pages);
        r->addAction(iconBtn(u"arrow-up"_s, u"Move up"_s, {}, Kind::Flat, Size::Small));
        r->addAction(iconBtn(u"arrow-down"_s, u"Move down"_s, {}, Kind::Flat, Size::Small));
        return r;
    };
    return specs({
        {u"Normal, hover, selected, pressed"_s, listCard({normal, hover, selected, down}), true},
        {u"Busy, locked, cannot be used, too long"_s, listCard({busy, locked, damaged, tooLong}), true},
        {u"One line"_s, listCard({row(u"Overview"_s, {}, u"house"_s), customers, offline}), true},
        {u"Order matters (Merge): handles, two rows or more"_s,
         listCard({ordered(u"Cover letter.pdf"_s, u"1 page"_s), ordered(u"Lease agreement 2026.pdf"_s, u"12 pages"_s)}), true},
    });
}

QWidget* tableSection()
{
    auto* card = new Card;
    card->body()->setContentsMargins(pad::list(), pad::list(), pad::list(), pad::list());
    auto* view = new QTableView(card);
    auto* model = new QStandardItemModel(4, 5, view);
    model->setHorizontalHeaderLabels({u"Number"_s, u"Customer"_s, u"Issued"_s, u"Total"_s, u"Status"_s});
    model->setHeaderData(3, Qt::Horizontal, static_cast<int>(Qt::AlignRight | Qt::AlignVCenter), Qt::TextAlignmentRole);
    const QList<QStringList> rows = {
        {u"INV-0024"_s, u"Brightside Bakery"_s, u"12 Dec 2026"_s, u"$1,350.00"_s, u"Issued"_s},
        {u"INV-0023"_s, u"The Honourable Company of Master Bakers and Confectioners of Northwind"_s, u"09 Dec 2026"_s,
         u"$11,220.40"_s, u"Issued"_s},
        {u"INV-0022"_s, u"Lindqvist Dental"_s, u"02 Dec 2026"_s, u"$814.40"_s, u"Part paid"_s},
        {u"INV-0021"_s, u"Kestrel Print Shop"_s, u"28 Nov 2026"_s, u"$2,916.00"_s, u"Paid"_s},
    };
    const QList<BadgeKind> kinds = {BadgeKind::Info, BadgeKind::Info, BadgeKind::Warning, BadgeKind::Success};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 5; ++c) {
            auto* item = new QStandardItem(rows.at(r).at(c));
            item->setEditable(false);
            if (c == 1 || c == 2) {
                item->setData(true, table::MutedRole);
            }
            if (c == 3) {
                item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            }
            if (c == 4) {
                item->setData(static_cast<int>(kinds.at(r)), table::BadgeRole);
            }
            model->setItem(r, c, item);
        }
    }
    view->setModel(model);
    styleTable(view);
    view->setAccessibleName(u"Invoices"_s);
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    view->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    view->horizontalHeader()->setSortIndicatorShown(true);
    view->horizontalHeader()->setSortIndicator(0, Qt::AscendingOrder);
    view->setProperty("hoverRow", 1);
    view->selectRow(2);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setFixedHeight(view->horizontalHeader()->sizeHint().height() +
                         (model->rowCount() * view->verticalHeader()->defaultSectionSize()) + scaled(2));
    card->body()->addWidget(view);
    return staged(card, u"Row 2 hover next to row 3 selected; a long name is cut where it does not fit, with the whole "
                        "of it in a tooltip"_s);
}

QWidget* details()
{
    auto* list = new DetailList;
    list->addRow(u"Customer"_s, u"Brightside Bakery"_s);
    list->addRow(u"Issued"_s, u"3 March 2027"_s);
    list->addRow(u"Due"_s, u"2 April 2027"_s);
    list->addRow(u"File"_s, u"/home/priya/Documents/Invoices/2027/INV-0024 Brightside Bakery.pdf"_s);
    return list;
}

QWidget* cards()
{
    const auto choice = [](const QString& title, const QString& text) {
        auto* c = new Card;
        c->setTitle(title);
        auto* words = label(text, Role::Body, Tone::Muted, c);
        words->setWordWrap(true);
        c->body()->addWidget(words);
        c->setClickable(true);
        QObject::connect(c, &Card::clicked, c, [c, title] { showToast(c->window(), u"\"%1\" was chosen"_s.arg(title)); });
        return c;
    };
    Card* hover = choice(u"Classic"_s, u"Tax invoice with a line for each item."_s);
    hover->setProperty("kstate", u"hover"_s);
    Card* chosen = choice(u"Modern"_s, u"Large totals, room for a logo."_s);
    chosen->setChosen(true);
    return specs({
        {u"Number card"_s, statCard(u"Balance due"_s, u"$4,983.20"_s, u"5 invoices, 5 customers"_s), true},
        {u"Number that needs attention"_s, statCard(u"Overdue"_s, u"$1,598.40"_s, u"2 invoices overdue"_s, true), true},
        {u"Clickable, hover"_s, hover, true},
        {u"Chosen"_s, chosen, true},
        {u"Details of one thing"_s, boxed(details(), 300), true},
        {u"Icon tiles: beside a name, the app's mark"_s,
         rowOf({new IconTile(u"file-text"_s, 36), new IconTile(u"receipt"_s, 56, true),
                brandMark(u"Invoice Desk"_s, u"receipt"_s)})},
        {u"A pane in the panel colour, its edge on a hairline"_s, [] {
             auto* pane = new Pane(nullptr, Qt::LeftEdge);
             pane->setFixedSize(scaled(220), scaled(72));
             return pane;
         }()},
    });
}

QWidget* badges()
{
    QMenu* menu = inlineMenu();
    addMenuItem(menu, u"file-text"_s, u"Export as PDF"_s);
    tk::ui::setProMark(addMenuItem(menu, u"layers"_s, u"Export as spreadsheet"_s), true);
    return specs({
        {u"States"_s, rowOf({badge(u"Draft"_s), badge(u"Issued"_s, BadgeKind::Info), badge(u"Paid"_s, BadgeKind::Success),
                             badge(u"Part paid"_s, BadgeKind::Warning), badge(u"14 days overdue"_s, BadgeKind::Danger)})},
        {u"App colour and a count"_s,
         rowOf({badge(u"New"_s, BadgeKind::Accent), badge(u"3"_s, BadgeKind::Count), badge(u"128"_s, BadgeKind::Count)})},
        {u"Pro mark"_s, rowOf({proMark(), label(u"Batch rename"_s), proMark()})},
        {u"In a menu"_s, menu},
    });
}

QWidget* progress()
{
    auto* known = new ProgressLine(u"Compressing 2 files"_s);
    known->setCount(u"1 of 2 done"_s);
    known->setFraction(0.48);
    QPushButton* cancel = btn(u"Cancel"_s);
    cancel->setToolTip(tipWithKey(u"Stop and keep what is done"_s, QKeySequence(Qt::Key_Escape)));
    auto* unknown = new ProgressLine(u"Downloading the dictionary..."_s);
    unknown->setFraction(-1.0);
    QPushButton* signing = btn(u"Sign in"_s, Kind::Primary);
    setBusy(signing, u"Signing in..."_s);
    auto* slow = new ProgressLine(u"Downloading the Accurate model"_s);
    slow->setCount(u"3.2 of 574 MB"_s);
    slow->setRate(u"26 kB/s"_s);
    slow->setFraction(3.2 / 574.0);
    slow->setRing(true);
    slow->setSweep(true);
    constexpr qint64 kLeftKb = (574 * 1024) - 3277;
    auto* why = statusLine(State::Note, u"Your connection is slow. This will take %1."_s.arg(aboutDuration(kLeftKb / 26)));
    QPushButton* stop = btn(u"Cancel"_s);
    stop->setToolTip(tipWithKey(u"Stop the download"_s, QKeySequence(Qt::Key_Escape)));
    return specs({
        {u"In a line"_s, busyLine(u"Reading page 3 of 23..."_s)},
        {u"In the middle of an empty area"_s, busyLine(u"Searching 4 dictionaries..."_s, true), true},
        {u"Bar: known amount, with Cancel"_s, column({known, cancel}), true},
        {u"Bar: amount not known"_s, unknown, true},
        {u"In a button"_s, signing},
        {u"Slow work: a ring and a sweep show life, with the rate and the time in plain words"_s,
         column({slow, why, stop}), true, true},
    });
}

QWidget* statusLines()
{
    return specs({
        {u"Note"_s, statusLine(State::Note, u"Your files stay on this computer."_s), true},
        {u"Warning"_s, statusLine(State::Warning, u"Locked with a password. Skipped unless you unlock it."_s), true},
        {u"Error, with the way on"_s,
         statusLine(State::Error, u"Could not save: the folder Rentals is read-only."_s, u"Choose another folder"_s), true},
        {u"Good news"_s, statusLine(State::Success, u"No damage found."_s), true},
        {u"Working"_s, statusLine(State::Busy, u"Checking 3 signatures..."_s), true},
        {u"Two lines: the icon stays on the first"_s,
         boxed(statusLine(State::Warning,
                          u"This file has form fields. Flattening them cannot be undone in the saved copy."_s),
               220)},
        {u"Note box"_s, new NoteBox(State::Note, u"Estimated from the images in the 2 files PDF Sumo can read."_s), true},
        {u"Warning box, with an action"_s,
         new NoteBox(State::Warning, u"This PDF is a scan with no text to search."_s, u"Open in OCR"_s), true},
        {u"Error box"_s,
         new NoteBox(State::Error, u"The backup did not run last night: the disk was full."_s, u"Back up now"_s), true},
    });
}

QWidget* emptyStates()
{
    auto* none = new EmptyState(u"users"_s, u"No customers yet"_s,
                                u"Customers are added when you write an invoice, or you can add them here."_s);
    none->addAction(btn(u"Add a customer"_s, Kind::Primary, u"plus"_s));
    none->addAction(btn(u"Import..."_s));
    auto* search = new EmptyState(u"search"_s, u"No invoice matches \"brightsde\""_s,
                                  u"Check the spelling, or search by number or amount."_s);
    search->addAction(btn(u"Clear search"_s));
    auto* good = new EmptyState(u"check"_s, u"Nothing needs attention"_s,
                                u"No invoice is overdue and no quotation is waiting."_s, EmptyKind::Good);
    auto* failed = new EmptyState(u"circle-alert"_s, u"Could not open the business file"_s,
                                  u"The file is on a drive that is not connected."_s, EmptyKind::Failed);
    failed->addAction(btn(u"Try again"_s, Kind::Primary));
    failed->addAction(btn(u"Choose another file..."_s));
    return specs({
        {u"Nothing here yet"_s, none, true},
        {u"A search with no result"_s, search, true},
        {u"Nothing to do: good news"_s, good, true},
        {u"Could not load"_s, failed, true},
    });
}

QWidget* searchAndPath()
{
    QLineEdit* typing = searchField(u"Search invoices"_s);
    typing->setText(u"bright"_s);
    freeze(typing, u"focus"_s);
    return specs({
        {u"Empty"_s, searchField(u"Search invoices"_s, QKeySequence(Qt::CTRL | Qt::Key_K)), true},
        {u"Typing"_s, typing, true},
        {u"Path"_s, new PathLine(u"/home/maria/Documents/Rentals/2026/Compressed by PDF Sumo"_s), true},
        {u"Short path"_s, new PathLine(u"/home/maria/Invoices"_s), true},
    });
}

QWidget* tabs()
{
    auto* second = new Tabs({u"All"_s, u"Unpaid"_s, u"Overdue"_s, u"Archived"_s});
    second->setCurrent(2);
    second->setProperty("hoverTab", 1);
    second->setTabUnavailable(3, u"Nothing has been archived yet."_s);
    return specs({
        {u"Normal"_s, new Tabs({u"All"_s, u"Unpaid"_s, u"Overdue"_s, u"Paid"_s}), true},
        {u"Hover on the second, last one unavailable"_s, second, true},
    });
}

void fillInvoiceMenu(QMenu* menu, bool frozen)
{
    addMenuHeading(menu, u"INV-0024"_s);
    addMenuItem(menu, u"file-text"_s, u"Open"_s, QKeySequence(Qt::Key_Return));
    QAction* duplicate = addMenuItem(menu, u"copy"_s, u"Duplicate"_s, QKeySequence(Qt::CTRL | Qt::Key_D));
    addMenuItem(menu, u"send"_s, u"Send by email..."_s);
    addMenuItem(menu, u"wallet"_s, u"Record a payment..."_s)->setEnabled(false);
    menu->addSeparator();
    addDangerItem(menu, u"trash"_s, u"Delete..."_s, QKeySequence(Qt::Key_Delete));
    if (frozen) {
        menu->setActiveAction(duplicate);
    }
}

QWidget* menus()
{
    QMenu* menu = inlineMenu();
    fillInvoiceMenu(menu, true);
    const auto toast = [](const QString& text, const QString& action = {}, State state = State::Success) -> QWidget* {
        return boxed(withShadow(new Toast(text, action, state), radius::card()), 0);
    };
    return specs({
        {u"Menu"_s, menu},
        {u"Tooltip"_s,
         column({tipSpecimen(u"Remove from the list"_s, u"Delete"_s),
                 tipSpecimen(u"/home/maria/Documents/Rentals/2026/Compressed by PDF Sumo/Lease agreement 2026 "
                             "(compressed).pdf"_s)})},
        {u"Toasts: done with Undo, done, failed with the way on (the app shows one at a time)"_s,
         column({toast(u"3 invoices deleted"_s, u"Undo"_s), toast(u"Path copied"_s),
                 toast(u"Could not send INV-0024: no internet connection."_s, u"Try again"_s, State::Error)},
                0),
         false, true},
    });
}

Sheet* deleteSheet()
{
    auto* sheet = new Sheet(u"Delete 3 invoices?"_s);
    sheet->body()->addWidget(new Paragraph(u"INV-0021, INV-0022 and INV-0023 will be deleted, with the 2 payments "
                                           "recorded on them. This cannot be undone."_s,
                                           sheet));
    const FootButtons foot = sheet->setFoot(u"Delete 3 invoices"_s, Kind::Destructive);
    QObject::connect(foot.primary, &QPushButton::clicked, sheet, [sheet] {
        QWidget* window = sheet->window();
        sheet->finish(true);
        showToast(window, u"3 invoices deleted"_s, u"Undo"_s, [window] { showToast(window, u"3 invoices restored"_s); });
    });
    return sheet;
}

Sheet* customerSheet()
{
    auto* sheet = new Sheet(u"New customer"_s);
    Field* name = Field::line(u"Name or company"_s, u"For example, Brightside Bakery"_s, sheet);
    Field* email = Field::line(u"Email"_s, u"name@example.com"_s, sheet);
    sheet->body()->addWidget(name);
    sheet->body()->addWidget(email);
    const FootButtons foot = sheet->setFoot(u"Add customer"_s);
    const auto check = [sheet, foot, edit = name->lineEdit()] {
        const bool empty = edit->text().trimmed().isEmpty();
        foot.primary->setEnabled(!empty);
        sheet->setFootLine(State::Note, empty ? u"Add a name to save."_s : QString());
    };
    QObject::connect(name->lineEdit(), &QLineEdit::textChanged, sheet, check);
    check();
    QObject::connect(foot.primary, &QPushButton::clicked, sheet, [sheet, edit = name->lineEdit()] {
        const QString added = edit->text().trimmed();
        const auto add = [sheet, added] {
            QWidget* window = sheet->window();
            sheet->finish(true);
            showToast(window, u"%1 added"_s.arg(added));
        };
        if (added.compare(u"Brightside Bakery"_s, Qt::CaseInsensitive) != 0) {
            add();
            return;
        }
        // A question from inside the form: it stands in for the form, and Cancel gives the form
        // back as it was.
        auto* question = new Sheet(u"Add a second Brightside Bakery?"_s);
        question->body()->addWidget(new Paragraph(
            u"Brightside Bakery is a customer already. A second one keeps its own invoices apart."_s, question));
        const FootButtons ask = question->setFoot(u"Add another"_s);
        QObject::connect(ask.primary, &QPushButton::clicked, question, [question, add] {
            question->finish(true);
            add();
        });
        question->openOver(sheet);
    });
    return sheet;
}

Sheet* sendingSheet()
{
    auto* sheet = new Sheet(u"Send INV-0024"_s);
    Field* to = Field::line(u"To"_s, {}, sheet);
    to->lineEdit()->setText(u"accounts@brightside.example"_s);
    to->lineEdit()->setEnabled(false);
    sheet->body()->addWidget(to);
    const FootButtons foot = sheet->setFoot(u"Send"_s);
    foot.primary->setEnabled(false);
    sheet->setFootLine(State::Busy, u"Sending..."_s);
    return sheet;
}

Sheet* shortcutsSheet()
{
    return new ShortcutSheet({{u"general"_s,
                               u"General"_s,
                               {{u"new"_s, u"New invoice"_s, u"Ctrl+N"_s},
                                {u"search"_s, u"Search"_s, u"Ctrl+K"_s},
                                {u"settings"_s, u"Settings"_s, u"Ctrl+,"_s}}},
                              {u"invoice"_s,
                               u"Invoice"_s,
                               {{u"edit"_s, u"Edit the selected line"_s, u"Enter|F2"_s},
                                {u"zoom"_s, u"Zoom in, zoom out"_s, u"Ctrl++;Ctrl+-"_s},
                                {u"print"_s, u"Print"_s, u"Ctrl+P"_s}}}});
}

QWidget* sheets()
{
    auto* holder = new QWidget;
    auto* flow = new SpecLayout(holder, [] { return size::sheetSmall() + (2 * shadowReach()); });
    const QList<std::pair<QString, Sheet*>> all = {
        {u"Confirm something that cannot be undone"_s, deleteSheet()},
        {u"A form, with a reason beside the grey button"_s, customerSheet()},
        {u"Working"_s, sendingSheet()},
        {u"Only shows something: ends in Close"_s, shortcutsSheet()},
    };
    for (const auto& [caption, sheet] : all) {
        auto* cell = new QWidget(holder);
        auto* box = new QVBoxLayout(cell);
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(0);
        box->addWidget(label(caption, Role::Small, Tone::Faint, cell));
        box->addWidget(withShadow(sheet, radius::sheet), 0, Qt::AlignLeft);
        box->addStretch(1);
        flow->addSpec(cell, false);
    }
    return staged(holder);
}

Rail* invoiceRail(bool folded)
{
    auto* rail = new Rail(u"Invoice Desk"_s, u"receipt"_s);
    rail->setAutoFold(false);
    rail->addPlace(u"house"_s, u"Overview"_s);
    rail->addPlace(u"file-text"_s, u"Invoices"_s);
    QAbstractButton* quotations = rail->addPlace(u"receipt"_s, u"Quotations"_s);
    rail->addPlace(u"wallet"_s, u"Payments"_s);
    rail->addGap();
    rail->addPlace(u"users"_s, u"Customers"_s);
    rail->addPlace(u"package"_s, u"Items and services"_s);
    rail->addPlace(u"chart-column"_s, u"Reports"_s);
    rail->addStretch();
    pressed(rail->addAction(u"settings"_s, u"Settings"_s));
    pressed(rail->addAction(u"ellipsis"_s, u"More"_s));
    rail->setStatus(u"Maple Lane Studio"_s, u"Backed up today, 02:16"_s);
    rail->setCurrent(1);
    quotations->setProperty("kstate", u"hover"_s);
    rail->setFolded(folded);
    rail->setFixedHeight(scaled(540));
    return rail;
}

QWidget* railAndToolbar()
{
    auto* rails = new QWidget;
    auto* pair = new QHBoxLayout(rails);
    pair->setContentsMargins(0, 0, 0, 0);
    pair->setSpacing(gap::sections());
    pair->addWidget(invoiceRail(false));
    pair->addWidget(invoiceRail(true));

    auto* tools = new QWidget;
    auto* bar = new ToolBar(tools);
    QPushButton* back = btn(u"All tools"_s, Kind::Flat, u"arrow-left"_s);
    back->setToolTip(tipWithKey(u"All tools"_s, QKeySequence(Qt::ALT | Qt::Key_Left)));
    bar->addWidget(back);
    bar->addSeparator();
    const auto add = [bar](const QString& icon, const QString& text, const QKeySequence& key) {
        QAction* a = action(icon, text, key, bar);
        a->setShortcutContext(Qt::WidgetShortcut);
        QObject::connect(a, &QAction::triggered, bar, [bar, text] { showToast(bar->window(), u"\"%1\" was pressed"_s.arg(text)); });
        return bar->addAction(a);
    };
    add(u"zoom-out"_s, u"Zoom out"_s, QKeySequence(Qt::CTRL | Qt::Key_Minus));
    bar->addWidget(new NumberLabel(u"100%"_s, Role::Body, bar));
    add(u"zoom-in"_s, u"Zoom in"_s, QKeySequence(Qt::CTRL | Qt::Key_Plus));
    bar->addSeparator();
    add(u"rotate-cw"_s, u"Rotate right"_s, QKeySequence(Qt::CTRL | Qt::Key_R));
    add(u"printer"_s, u"Print"_s, QKeySequence(Qt::CTRL | Qt::Key_P))->setProperty("kstate", u"hover"_s);
    bar->addStretch();
    bar->addWidget(btn(u"Save"_s, Kind::Primary));

    auto* right = new QVBoxLayout(tools);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(gap::items());
    right->addWidget(bar);
    right->addWidget(tipSpecimen(u"Print"_s, u"Ctrl+P"_s), 0, Qt::AlignLeft);
    right->addStretch(1);
    return staged(new BesideOrUnder(rails, tools, 232 + 60 + 24 + 24 + 520));
}

// ---- the sheets every app shares ----

void say(QWidget* from, const QString& text)
{
    showToast(from->window(), text);
}

SettingsSheet* settingsSheet()
{
    auto* sheet = new SettingsSheet;
    SettingsPage* general = sheet->addPage(u"settings"_s, u"General"_s);
    SettingsSection* start = general->addSection(u"Start"_s);
    const auto wire = [sheet](Switch* toggle) {
        QObject::connect(toggle, &Switch::toggled, sheet, [sheet, toggle](bool on) {
            say(sheet, u"\"%1\" is now %2"_s.arg(toggle->text(), on ? u"on"_s : u"off"_s));
        });
        return toggle;
    };
    wire(start->addSwitch(u"Start with the computer"_s));
    Switch* tray = start->addSwitch(u"Keep running in the tray when the window is closed"_s, u"Reminders still arrive."_s);
    tray->setChecked(true);
    wire(tray);
    SettingsSection* region = general->addSection(u"Language and region"_s);
    region->addFields({Field::combo(u"Language"_s, {u"Same as the desktop (English)"_s, u"English"_s, u"Deutsch"_s}),
                       Field::combo(u"Dates"_s, {u"12 Dec 2026"_s, u"12/12/2026"_s, u"2026-12-12"_s})});

    sheet->addAppearancePage();

    SettingsPage* keys = sheet->addPage(u"keyboard"_s, u"Shortcuts"_s);
    SettingsSection* common = keys->addSection(u"Everywhere"_s);
    for (const auto& [name, key] : QList<std::pair<QString, QString>>{
             {u"New invoice"_s, u"Ctrl+N"_s}, {u"Search"_s, u"Ctrl+K"_s}, {u"Settings"_s, u"Ctrl+,"_s}}) {
        auto* row = new ListRow(name);
        row->setFlush(true);
        row->addAction(keyCaps(key, row));
        common->addRow(row, name + u' ' + key);
    }

    SettingsPage* backup = sheet->addPage(u"save"_s, u"Backup"_s);
    SettingsSection* copies = backup->addSection(u"Copies"_s);
    Switch* nightly = copies->addSwitch(u"Back up every night"_s, u"The last 7 copies are kept."_s);
    nightly->setChecked(true);
    wire(nightly);
    auto* where = new PathLine(u"/home/maria/Backups/Invoice Desk"_s);
    QObject::connect(where, &PathLine::showInFolderRequested, sheet, [sheet] { say(sheet, u"The folder would open"_s); });
    copies->addRow(where, u"Backup folder"_s);

    SettingsPage* help = sheet->addPage(u"life-buoy"_s, u"Help and about"_s);
    SettingsSection* more = help->addSection(u"Help"_s);
    QPushButton* about = btn(u"About Invoice Desk"_s);
    more->addRow(about, u"About version"_s);
    return sheet;
}

WhatsNewSheet* whatsNewSheet()
{
    Release fromChangelog{u"2.5"_s, {}, u"Faster with long customer lists, and a few fixes."_s,
                          {{u"Added"_s,
                            {u"Search the customer list by town or tax number."_s,
                             u"Duplicate an invoice from its menu."_s}},
                           {u"Fixed"_s, {u"The due date no longer moves when the invoice date is edited."_s}}}};
    return new WhatsNewSheet({
        fromChangelog,
        {u"2.4"_s,
         {{u"sparkles"_s, u"Quotations become invoices in one step"_s,
           u"Open an accepted quotation and choose Make invoice."_s},
          {u"search"_s, u"Search finds amounts"_s, u"Type 1350 to find every document for that total."_s},
          {u"bug"_s, u"Fixed"_s, u"The due date no longer moves when the invoice date is edited."_s}}},
        {u"2.3"_s,
         {{u"printer"_s, u"Print several invoices at once"_s, u"Select them in the list and choose Print."_s},
          {u"bug"_s, u"Fixed"_s, u"Long customer names no longer push the total off the page."_s}}},
    });
}

ReportSheet* reportSheet()
{
    auto* sheet = new ReportSheet({{u"Invoice Desk 2.4.0 · snap · Qt 6.11"_s,
                                    u"KDE Plasma 6.5 · Wayland · 1.25x · en_GB"_s},
                                   u"nothing from your invoices"_s});
    sheet->textArea()->setPlainText(
        u"I pressed Send on INV-0024 and nothing happened. I expected the email window to open."_s);
    QObject::connect(sheet, &ReportSheet::openPageRequested, sheet, [sheet] {
        QWidget* window = sheet->window();
        sheet->finish(true);
        showToast(window, u"The report page would open in the browser"_s);
    });
    return sheet;
}

// A stand-in for an app's own icon: its glyph on a coloured square, as a store icon would be.
QIcon appPicture(const QString& glyph, const QColor& colour)
{
    const int side = 72;
    QPixmap picture(side, side);
    picture.fill(Qt::transparent);
    QPainter p(&picture);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(colour);
    p.drawRoundedRect(QRectF(4, 4, side - 8, side - 8), 16, 16);
    p.drawPixmap(18, 18, icons::pixmap(glyph, Qt::white, 36));
    p.end();
    return QIcon(picture);
}

QList<OtherApp> otherApps()
{
    const auto app = [](const QString& glyph, const QColor& colour, const QString& name, const QString& line,
                        bool installed = false) {
        OtherApp other{glyph, name, line, QUrl(u"https://example.com/"_s + name.toLower().remove(u' ')), {}, {}, installed};
        other.picture = appPicture(glyph, colour);
        other.id = name.toLower().remove(u' ');
        return other;
    };
    return {app(u"layers"_s, QColor(0xD9, 0x3A, 0x2B), u"PDF Sumo"_s, u"Every PDF job, offline: merge, split, compress and sign"_s),
            app(u"book-open"_s, QColor(0x1F, 0x6F, 0xD1), u"Omnidict"_s, u"Offline dictionary for any language"_s, true),
            app(u"type"_s, QColor(0x2E, 0x8B, 0x57), u"Glate"_s, u"Translate text between languages"_s),
            app(u"image"_s, QColor(0x8E, 0x44, 0xAD), u"PixelFx"_s, u"Quick image retouching"_s),
            app(u"pencil"_s, QColor(0x25, 0x3F, 0xC8), u"Paraphrase"_s, u"Private grammar checker and rewriter that runs offline"_s),
            app(u"file-text"_s, QColor(0x6D, 0x3C, 0xE0), u"Scripwave"_s, u"Recordings into text and subtitles, on this computer"_s)};
}

MoreAppsSheet* moreAppsSheet()
{
    auto* sheet = new MoreAppsSheet;
    const QList<OtherApp> apps = otherApps();
    sheet->setApps(apps);
    sheet->setStatus(u"%1 apps."_s.arg(apps.size()));
    QObject::connect(sheet, &MoreAppsSheet::refreshRequested, sheet, [sheet, count = apps.size()] {
        sheet->setRefreshing(true);
        sheet->setStatus(u"Getting the latest list..."_s);
        QTimer::singleShot(900, sheet, [sheet, count] {
            sheet->setRefreshing(false);
            sheet->setStatus(u"Up to date: %1 apps."_s.arg(count));
        });
    });
    QObject::connect(sheet, &MoreAppsSheet::getRequested, sheet,
                     [sheet](const QString& id) { say(sheet, u"The software centre would open on %1"_s.arg(id)); });
    QObject::connect(sheet, &MoreAppsSheet::linkActivated, sheet,
                     [sheet](const QUrl& url) { say(sheet, u"%1 would open in the browser"_s.arg(url.toDisplayString())); });
    return sheet;
}

AboutSheet* aboutSheet()
{
    AboutInfo info;
    info.appName = u"Invoice Desk"_s;
    info.version = u"2.4.0"_s;
    info.mark = u"receipt"_s;
    info.versionDetails = u"Invoice Desk 2.4.0 · snap · KDE Plasma 6.5 · Wayland"_s;
    info.links = {{u"external-link"_s, u"Product page"_s, QUrl(u"https://example.com/invoice-desk"_s)},
                  {u"external-link"_s, u"Source code"_s, QUrl(u"https://example.com/invoice-desk/source"_s)},
                  {u"heart"_s, u"Donate"_s, QUrl(u"https://example.com/donate"_s)}};
    info.moreApps = otherApps().mid(0, 2);
    info.allApps = true;
    auto* sheet = new AboutSheet(info);
    QObject::connect(sheet, &AboutSheet::linkActivated, sheet,
                     [sheet](const QUrl& url) { say(sheet, u"%1 would open in the browser"_s.arg(url.toDisplayString())); });
    const auto go = [sheet](const QString& which) {
        return [sheet, which] {
            QWidget* window = sheet->window();
            if (sheet->isOpen()) {
                openOverlay(window, which);
            } else {
                say(sheet, u"That sheet would open"_s);
            }
        };
    };
    QObject::connect(sheet, &AboutSheet::whatsNewRequested, sheet, go(u"whatsnew"_s));
    QObject::connect(sheet, &AboutSheet::reportRequested, sheet, go(u"report"_s));
    QObject::connect(sheet, &AboutSheet::shortcutsRequested, sheet, go(u"sheet"_s));
    QObject::connect(sheet, &AboutSheet::allAppsRequested, sheet, go(u"moreapps"_s));
    QObject::connect(sheet, &AboutSheet::legalNoticesRequested, sheet,
                     [sheet] { say(sheet, u"The credits would open"_s); });
    return sheet;
}

AboutSheet* aboutSheetWithLegal()
{
    AboutInfo info;
    info.appName = u"Invoice Desk"_s;
    info.version = u"2.4.0"_s;
    info.mark = u"receipt"_s;
    info.line = u"Your invoices stay on this computer."_s;
    info.madeBy = u"Made by Ktechpit."_s;
    info.legalNotices = true;
    info.links = {{u"external-link"_s, u"Product page"_s, QUrl(u"https://example.com/invoice-desk"_s)}};
    auto* sheet = new AboutSheet(info);
    QObject::connect(sheet, &AboutSheet::legalNoticesRequested, sheet,
                     [sheet] { say(sheet, u"The credits would open"_s); });
    return sheet;
}

QWidget* sheetSpecimens(const QList<std::pair<QString, Sheet*>>& all, int least)
{
    auto* holder = new QWidget;
    auto* flow = new SpecLayout(holder, [least] { return scaled(least) + (2 * shadowReach()); });
    for (const auto& [caption, sheet] : all) {
        auto* cell = new QWidget(holder);
        auto* box = new QVBoxLayout(cell);
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(0);
        box->addWidget(label(caption, Role::Small, Tone::Faint, cell));
        box->addWidget(withShadow(sheet, radius::sheet), 0, Qt::AlignLeft);
        box->addStretch(1);
        flow->addSpec(cell, false);
    }
    return holder;
}

QWidget* sharedSheets()
{
    auto* holder = new QWidget;
    auto* column = new QVBoxLayout(holder);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::sections());
    column->addWidget(sheetSpecimens(
        {{u"Settings: pages at the side, changes apply at once, so the one button is Close"_s, settingsSheet()}}, 720));
    SettingsSheet* appearance = settingsSheet();
    appearance->setCurrentPage(1);
    column->addWidget(sheetSpecimens(
        {{u"Settings, Appearance: the size of text and controls applies at once. Try it"_s, appearance}}, 720));
    column->addWidget(sheetSpecimens({{u"What's new: older versions in the list at the top"_s, whatsNewSheet()},
                                      {u"Report a problem: shows exactly what is sent"_s, reportSheet()},
                                      {u"About"_s, aboutSheet()},
                                      {u"About, with a promise and credits"_s, aboutSheetWithLegal()},
                                      {u"Keyboard shortcuts: search in the title row"_s, shortcutsSheet()}},
                                     480));
    column->addWidget(sheetSpecimens(
        {{u"More apps: every app with its own icon, from the main menu or See all apps in About"_s, moreAppsSheet()}}, 640));
    return staged(holder);
}

// A small stand-in for a window, to show the drop panel over.
QWidget* dropSpecimen(const QString& caption, bool held, const DropVerdict& verdict)
{
    auto* cell = new QWidget;
    auto* box = new QVBoxLayout(cell);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(gap::related());
    box->addWidget(label(caption, Role::Small, Tone::Faint, cell));
    auto* window = new Card(cell);
    auto* empty = new EmptyState(u"file-text"_s, u"No files yet"_s, u"Add PDFs, or drop them anywhere on the window."_s);
    QPushButton* add = btn(u"Add files"_s, Kind::Primary, u"plus"_s);
    empty->addAction(add);
    window->body()->addWidget(empty);
    auto* drop = new DropArea(window, [](const QMimeData* data) {
        const QList<QUrl> urls = data->urls();
        const auto pdfs = std::count_if(urls.begin(), urls.end(),
                                        [](const QUrl& url) { return url.path().endsWith(u".pdf", Qt::CaseInsensitive); });
        if (pdfs == 0) {
            return DropVerdict{false, u"These files cannot be added"_s, u"PDF Sumo takes PDF files."_s};
        }
        const auto others = urls.size() - pdfs;
        return DropVerdict{true, pdfs == 1 ? u"Drop to add 1 PDF"_s : u"Drop to add %1 PDFs"_s.arg(pdfs),
                           others == 0   ? QString()
                           : others == 1 ? u"1 other file is not a PDF and will be left out."_s
                                         : u"%1 other files are not PDFs and will be left out."_s.arg(others)};
    });
    QObject::connect(drop, &DropArea::dropped, window, [window](const QMimeData* data) {
        showToast(window->window(), u"%1 files would be added"_s.arg(data->urls().size()));
    });
    QObject::connect(drop, &DropArea::refused, window,
                     [window] { showToast(window->window(), u"Nothing was added: none of these is a PDF"_s, {}, {}, State::Error); });
    if (held) {
        drop->showVerdict(verdict);
    }
    box->addWidget(window);
    return cell;
}

QWidget* dropping()
{
    auto* holder = new QWidget;
    auto* flow = new SpecLayout(holder, [] { return scaled(340); });
    flow->addSpec(dropSpecimen(u"Nothing held over it: nothing shows. Try dropping files"_s, false, {}), false);
    flow->addSpec(dropSpecimen(u"Files held over it: what letting go will do"_s, true,
                               {true, u"Drop to add 2 PDFs"_s, u"1 other file is not a PDF and will be left out."_s}),
                  false);
    flow->addSpec(dropSpecimen(u"Files it cannot take: says so, and what it takes"_s, true,
                               {false, u"These files cannot be added"_s, u"PDF Sumo takes PDF files."_s}),
                  false);
    return staged(holder);
}


QWidget* live()
{
    const auto opener = [](const QString& text, const QString& which) {
        QPushButton* b = button(text);
        QObject::connect(b, &QPushButton::clicked, b, [b, which] { openOverlay(b->window(), which); });
        return b;
    };
    QPushButton* menuButton = button(u"Invoice"_s);
    setOpensMenu(menuButton);
    auto* menu = new QMenu(menuButton);
    fillInvoiceMenu(menu, false);
    menuButton->setMenu(menu);
    return specs({
        {u"A form in a sheet"_s, opener(u"New customer..."_s, u"form"_s)},
        {u"A confirmation"_s, opener(u"Delete 3 invoices..."_s, u"confirm"_s)},
        {u"A sheet that only shows something"_s, opener(u"Keyboard shortcuts"_s, u"sheet"_s)},
        {u"A toast with Undo"_s, opener(u"Delete an invoice"_s, u"toast"_s)},
        {u"A menu"_s, menuButton},
        {u"Settings"_s, opener(u"Settings"_s, u"settings"_s)},
        {u"What's new"_s, opener(u"What's new"_s, u"whatsnew"_s)},
        {u"About"_s, opener(u"About Invoice Desk"_s, u"about"_s)},
        {u"Report a problem"_s, opener(u"Report a problem..."_s, u"report"_s)},
        {u"More apps"_s, opener(u"More apps from Ktechpit"_s, u"moreapps"_s)},
    });
}

} // namespace

void openOverlay(QWidget* window, const QString& which)
{
    if (which == u"form") {
        customerSheet()->open(window);
    } else if (which == u"confirm") {
        deleteSheet()->open(window);
    } else if (which == u"sheet") {
        shortcutsSheet()->open(window);
    } else if (which == u"settings") {
        settingsSheet()->open(window);
    } else if (which == u"appearance") {
        SettingsSheet* sheet = settingsSheet();
        sheet->setCurrentPage(1);
        sheet->open(window);
    } else if (which == u"whatsnew") {
        whatsNewSheet()->open(window);
    } else if (which == u"about") {
        aboutSheet()->open(window);
    } else if (which == u"report") {
        reportSheet()->open(window);
    } else if (which == u"moreapps") {
        moreAppsSheet()->open(window);
    } else if (which == u"drop" || which == u"droprefuse") {
        auto* drop = window->findChild<DropArea*>(u"galleryDrop"_s, Qt::FindDirectChildrenOnly);
        if (drop == nullptr) {
            drop = new DropArea(window, {});
            drop->setObjectName(u"galleryDrop"_s);
        }
        drop->showVerdict(which == u"drop" ? DropVerdict{true, u"Drop to add 2 PDFs"_s,
                                                         u"1 other file is not a PDF and will be left out."_s}
                                           : DropVerdict{false, u"These files cannot be added"_s, u"PDF Sumo takes PDF files."_s});
    } else if (which == u"toast") {
        showToast(window, u"INV-0024 deleted"_s, u"Undo"_s, [window] { showToast(window, u"INV-0024 restored"_s); });
    } else if (which == u"menu") {
        auto* menu = new QMenu(window);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        fillInvoiceMenu(menu, false);
        menu->popup(window->mapToGlobal(QPoint(pad::page(), pad::page())));
    } else if (which == u"tip") {
        QToolTip::showText(window->mapToGlobal(QPoint(pad::page(), pad::page())), tipWithKey(u"Print"_s, QKeySequence(Qt::CTRL | Qt::Key_P)), window);
    } else if (which == u"export") {
        const auto buttons = window->findChildren<QPushButton*>();
        for (QPushButton* button : buttons) {
            if (button->text() == u"Export" && button->isVisible()) {
                scrollIntoView(button);
                QTimer::singleShot(100, button, [button] { button->click(); });
                return;
            }
        }
    } else if (which == u"list") {
        // The drop-down specimen, scrolled into view first: a popup opens from where its field is.
        const auto lists = window->findChildren<QComboBox*>();
        for (QComboBox* list : lists) {
            if (list->currentText() == u"Next to each original" && list->isVisible()) {
                scrollIntoView(list);
                QTimer::singleShot(100, list, [list] { list->showPopup(); });
                return;
            }
        }
    }
}

QList<Section> buildSections(QWidget* /*parent*/)
{
    return {
        {u"button"_s, u"Button"_s,
         u"One filled button per screen: the thing the screen is for. Everything else is quiet. A grey main button "
         "always has its reason beside it in words. A button that works shows a ring and says what it is doing."_s,
         buttons()},
        {u"field"_s, u"Text field"_s,
         u"The label sits above, help or the error below. The outline is strong enough to see where to click. An "
         "error says what is wrong and what to do, in words, beside the field."_s,
         fields()},
        {u"dropdown"_s, u"Drop-down list"_s,
         u"Shows its choice in full when open; closed, a long choice is cut with the whole of it in a tooltip."_s,
         dropDowns()},
        {u"choices"_s, u"Segments, switch, check box, radio"_s,
         u"Segments for two to four views or modes that exclude each other. A switch for something that takes effect "
         "at once. A check box for a choice that waits for the main button."_s,
         choices()},
        {u"slider"_s, u"Slider"_s,
         u"For a value set by eye. Where the exact value matters, a number box stands beside it. A painted one shows "
         "what each place on it gives."_s,
         sliders()},
        {u"rows"_s, u"List row"_s,
         u"Rows have no lines between them: a hover shade and room do the work. One line cuts with the whole of it in "
         "a tooltip, a note wraps and the row grows."_s,
         listRows()},
        {u"table"_s, u"Table"_s,
         u"No grid lines, one hairline under the headings. Numbers, amounts and dates are right-aligned in fixed-width "
         "digits so they line up. The sorted column shows its arrow."_s,
         tableSection()},
        {u"card"_s, u"Card"_s,
         u"A card is a lighter shade than the page, with no outline and no shadow. A card that can be clicked "
         "brightens on hover; a chosen card gets a ring in the app colour."_s,
         cards()},
        {u"badge"_s, u"Badge and the Pro mark"_s,
         u"A badge is a state in one or two words, never a sentence and never a button. The Pro mark is small and "
         "grey."_s,
         badges()},
        {u"progress"_s, u"Progress"_s,
         u"Work the user waits on always shows a ring or a bar with words that say what is happening. A bar when the "
         "amount is known, a ring when it is not."_s,
         progress()},
        {u"status"_s, u"Status lines and notes"_s,
         u"One look and one wording for each state. The icon sits on the middle of the first line. Good news is green "
         "or plain, never amber."_s,
         statusLines()},
        {u"empty"_s, u"Empty state"_s,
         u"An empty area says why it is empty and offers the next step. While it is still loading it shows a ring, not "
         "the empty message."_s,
         emptyStates()},
        {u"search"_s, u"Search and path line"_s,
         u"The search field says what it searches. Once there is text, a clear button appears. A path is cut in the "
         "middle so the end stays readable, with a copy button and Show in folder."_s,
         searchAndPath()},
        {u"tabs"_s, u"Tabs"_s, u"Tabs switch between views of the same thing inside a page."_s, tabs()},
        {u"menu"_s, u"Menu, tooltip and toast"_s,
         u"Every menu item has an icon and shows its key. A tooltip names the action and its key. A toast confirms "
         "what was done in the past tense, offers Undo where the action can be undone, and leaves on its own."_s,
         menus()},
        {u"sheet"_s, u"Sheet"_s,
         u"A sheet has its title, a Close button with a name at the top right, and its buttons at the bottom: a note "
         "at the left, Cancel, then the main button at the far right. Esc and a click outside close it too."_s,
         sheets()},
        {u"shared"_s, u"The sheets every app shares"_s,
         u"Settings, What's new, About and Report a problem look and read the same in every app. Each is filled "
         "with the app's own content."_s,
         sharedSheets()},
        {u"drop"_s, u"Dropping files"_s,
         u"The whole window is the target. While files are held over it the window says what letting go will do, "
         "or that it cannot take them; letting go outside leaves nothing behind."_s,
         dropping()},
        {u"rail"_s, u"Side rail and toolbar"_s,
         u"The rail holds the app's places; it folds to icons in a narrow window, with the names in tooltips. A "
         "toolbar holds the actions of the page; every icon button has a tooltip with its key."_s,
         railAndToolbar()},
        {u"live"_s, u"Try the real ones"_s,
         u"The sheets, the toast and the menu above are drawn in place. These open the real ones over this window."_s,
         live()},
    };
}

} // namespace gallery
