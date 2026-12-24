// SPDX-License-Identifier: MIT
#include "internal.h"
#include "paint.h"
#include "tk/ui/buttons.h"
#include "tk/ui/icons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QAction>
#include <QApplication>
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QMenu>
#include <QEvent>
#include <QGuiApplication>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QProxyStyle>
#include <QPushButton>
#include <QRadioButton>
#include <QAbstractSlider>
#include <QScreen>
#include <QScrollBar>
#include <QStyleFactory>
#include <QStyleOptionComboBox>
#include <QStylePainter>
#include <QStyleOptionButton>
#include <QStyleOptionMenuItem>
#include <QStyleOptionToolButton>
#include <QToolButton>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui::internal {

namespace {

constexpr int kSubmenuGap = 4;
constexpr const char* kOpensOver = "kOpensOver";
constexpr const char* kRightEdges = "kRightEdges";

int menuInset()
{
    return gap::small();
}

// While a menu is being sized its rows have no place yet, so the row is found by its words.
const QAction* actionOf(const QStyleOptionMenuItem& item, const QWidget* widget)
{
    const auto* menu = qobject_cast<const QMenu*>(widget);
    if (menu == nullptr) {
        return nullptr;
    }
    if (const QAction* hit = menu->actionAt(item.rect.center()); hit != nullptr) {
        return hit;
    }
    const QString words = item.text.section(u'\t', 0, 0);
    const auto actions = menu->actions();
    for (const QAction* action : actions) {
        if (!action->isSeparator() && action->isVisible() && action->text() == words) {
            return action;
        }
    }
    return nullptr;
}

bool hasEndColumn(const QStyleOptionMenuItem& item)
{
    return item.menuItemType == QStyleOptionMenuItem::SubMenu;
}

QSize menuItemSize(const QStyleOptionMenuItem& item, const QSize& contents, const QWidget* widget)
{
    if (item.menuItemType == QStyleOptionMenuItem::Separator) {
        return {contents.width(), 1 + (2 * gap::small())};
    }
    int width = (2 * (menuInset() + pad::row())) + contents.width() + size::icon() + gap::items();
    if (item.reservedShortcutWidth > 0) {
        width += gap::sections();
    }
    if (hasEndColumn(item)) {
        width += size::icon() + gap::items();
    }
    const QAction* action = actionOf(item, widget);
    if (action != nullptr && action->property("pro").toBool()) {
        width += gap::related() + paint::proSize().width();
    }
    if (item.checkType != QStyleOptionMenuItem::NotCheckable && item.checked) {
        const QString words = item.text.section(u'\t', 0, 0);
        width += QFontMetrics(ui::font(Role::BodyStrong)).horizontalAdvance(words) -
                 QFontMetrics(ui::font(Role::Body)).horizontalAdvance(words) + 1;
    }
    // A menu is never narrower than 220 px, and its rows are as wide as it is.
    return {std::max(width, scaled(220) - 2), size::control() + gap::tight()};
}

void drawMenuItem(const QStyleOptionMenuItem& item, QPainter* painter, const QWidget* widget)
{
    const Tokens& t = tokens();
    const QRect outer = item.rect.adjusted(menuInset(), 0, -menuInset(), 0);
    if (item.menuItemType == QStyleOptionMenuItem::Separator) {
        painter->fillRect(QRect(outer.left() + gap::small(), outer.center().y(), outer.width() - (2 * gap::small()), 1),
                          t.borderRaised);
        return;
    }
    if (item.menuItemType != QStyleOptionMenuItem::Normal && item.menuItemType != QStyleOptionMenuItem::SubMenu &&
        item.menuItemType != QStyleOptionMenuItem::DefaultItem) {
        return;
    }
    const QAction* action = actionOf(item, widget);
    const bool enabled = item.state.testFlag(QStyle::State_Enabled);
    const bool checked = item.checkType != QStyleOptionMenuItem::NotCheckable && item.checked;
    const bool danger = action != nullptr && action->property("danger").toBool();
    const int half = gap::tight() / 2;
    const QRect row = outer.adjusted(0, half, 0, -(gap::tight() - half));
    const qreal dpr = widget != nullptr ? widget->devicePixelRatioF() : 1.0;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (enabled && item.state.testFlag(QStyle::State_Selected)) {
        paint::fillRounded(painter, row, radius::control, t.hover);
    }
    if (!enabled) {
        painter->setOpacity(0.7);
    }
    const QColor fore = !enabled ? t.faint : danger ? t.danger : t.text;
    const int icon = size::icon();
    int left = row.left() + pad::row();
    int right = row.right() + 1 - pad::row();
    const int middle = row.center().y() + 1;
    if (checked) {
        painter->drawPixmap(left, middle - (icon / 2), icons::pixmap(u"check"_s, enabled ? t.accent : t.faint, icon, dpr));
    } else if (!item.icon.isNull()) {
        painter->drawPixmap(left, middle - (icon / 2),
                            item.icon.pixmap(QSize(icon, icon), dpr, enabled ? QIcon::Normal : QIcon::Disabled));
    }
    left += icon + gap::items();
    if (hasEndColumn(item)) {
        painter->drawPixmap(right - icon, middle - (icon / 2),
                            icons::pixmap(u"chevron-right"_s, enabled ? t.muted : t.faint, icon, dpr));
        right -= icon + gap::items();
    }
    QString text = item.text;
    QString shortcut;
    if (const qsizetype tab = text.indexOf(u'\t'); tab >= 0) {
        shortcut = action != nullptr && !action->shortcut().isEmpty() ? keyText(action->shortcut()) : text.mid(tab + 1);
        text = text.left(tab);
    }
    const QRect area(left, row.top(), right - left, row.height());
    constexpr int kFlags = Qt::AlignVCenter | Qt::TextHideMnemonic | Qt::TextSingleLine;
    if (!shortcut.isEmpty()) {
        painter->setFont(ui::font(Role::Small));
        painter->setPen(t.faint);
        // A key reads left to right, in a right-to-left menu too.
        painter->drawText(area, kFlags | Qt::AlignRight, leftToRightRun(shortcut));
    }
    QFont f = item.font;
    if (checked) {
        f.setWeight(ui::font(Role::BodyStrong).weight());
    }
    painter->setFont(f);
    painter->setPen(fore);
    QRect drawn;
    painter->drawText(area, kFlags | Qt::AlignLeft, text, &drawn);
    if (action != nullptr && action->property("pro").toBool()) {
        const QSize mark = paint::proSize();
        paint::proMark(painter, QRectF(drawn.right() + 1 + gap::related(), middle - (mark.height() / 2.0), mark.width(),
                                       mark.height()));
    }
    painter->restore();
}

QRect menuBox(const QMenu* menu)
{
    return menu->rect().marginsRemoved(popupMargins(menu, paint::Lift::Floating));
}

const QMenu* openParentOf(const QMenu* menu)
{
    const auto owners = menu->menuAction()->associatedObjects();
    for (QObject* owner : owners) {
        if (const auto* m = qobject_cast<const QMenu*>(owner); m != nullptr && m != menu && m->isVisible()) {
            return m;
        }
    }
    return nullptr;
}

// The whole box stays on the screen `from` is on, as far as it fits there; Wayland sees to that
// itself, and does not tell where the window is.
void placeOver(QMenu* menu, const QRect& from, bool rightEdges)
{
    QRect box = menuBox(menu);
    box.moveBottom(from.top() - gap::small() - 1);
    if (rightEdges) {
        box.moveRight(from.right());
    } else {
        box.moveLeft(from.left());
    }
    const QScreen* screen = QGuiApplication::screenAt(from.center());
    if (screen != nullptr && !QGuiApplication::platformName().startsWith(u"wayland")) {
        const QRect room = screen->availableGeometry();
        box.moveLeft(std::max(room.left(), std::min(box.left(), room.right() + 1 - box.width())));
        box.moveTop(std::max(room.top(), box.top()));
    }
    menu->move(box.topLeft() - menuBox(menu).topLeft());
}

// Qt places a menu's window; what the user sees is the box inside its shadow, so that goes where
// the window was put. A submenu stands beside its parent's box, level with the item it came from.
void placeMenu(QMenu* menu)
{
    if (!menu->isWindow()) {
        return;
    }
    const QMargins shadow = popupMargins(menu, paint::Lift::Floating);
    if (const QVariant over = menu->property(kOpensOver); over.isValid()) {
        menu->setProperty(kOpensOver, QVariant());
        placeOver(menu, over.toRect(), menu->property(kRightEdges).toBool());
        return;
    }
    const QMenu* parent = openParentOf(menu);
    if (parent == nullptr) {
        if (!shadow.isNull()) {
            menu->move(menu->pos() - QPoint(shadow.left(), shadow.top()));
        }
        return;
    }
    const QRect outer = menuBox(parent).translated(parent->pos());
    QRect box = menuBox(menu).translated(menu->pos());
    if (box.center().x() < outer.center().x()) {
        box.moveRight(outer.left() - kSubmenuGap - 1);
    } else {
        box.moveLeft(outer.right() + kSubmenuGap + 1);
    }
    const QList<QAction*> items = menu->actions();
    if (parent->activeAction() != nullptr && !items.isEmpty() && !shadow.isNull()) {
        const int itemTop = parent->mapToGlobal(parent->actionGeometry(parent->activeAction()).topLeft()).y();
        box.moveTop(itemTop - (menu->actionGeometry(items.first()).top() - shadow.top()));
    }
    menu->move(box.topLeft() - QPoint(shadow.left(), shadow.top()));
}

void closeMenus()
{
    while (auto* open = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
        open->close();
    }
}

bool isOurToolButton(const QWidget* widget)
{
    return widget != nullptr && widget->property("kind").isValid();
}

// The box of a menu or tooltip: on its shadow with rounded corners where the desktop can show
// that, a plain rectangle with a hairline where it cannot.
void floatingBox(QPainter* painter, const QRect& whole, const QWidget* popup, qreal corner, paint::Lift lift)
{
    const Tokens& t = tokens();
    const bool floats = popup == nullptr || !popup->isWindow() || isLifted(popup);
    const QRectF box(whole.marginsRemoved(popupMargins(popup, lift)));
    if (isLifted(popup)) {
        paint::shadow(painter, box, corner, lift);
    }
    const qreal r = floats ? corner : 0.0;
    paint::fillRounded(painter, box, r, t.elevated);
    paint::strokeRounded(painter, box, r, t.borderRaised, 1.0);
}

class KStyle : public QProxyStyle
{
public:
    KStyle()
        : QProxyStyle(QStyleFactory::create(u"Fusion"_s))
    {}

    int styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget,
                  QStyleHintReturn* returnData) const override
    {
        switch (hint) {
        case SH_Slider_AbsoluteSetButtons:
            return Qt::LeftButton;
        case SH_ComboBox_Popup:
            return 0;
        case SH_ComboBox_PopupFrameStyle:
            return QFrame::NoFrame;
        case SH_ComboBox_AllowWheelScrolling:
            return 0;
        case SH_ToolTip_WakeUpDelay:
            return 500;
        case SH_LineEdit_PasswordCharacter:
            return 0x2022;
        case SH_Menu_Scrollable:
            return 1;
        default:
            return QProxyStyle::styleHint(hint, option, widget, returnData);
        }
    }

    void polish(QWidget* widget) override
    {
        if (auto* menu = qobject_cast<QMenu*>(widget)) {
            liftPopup(menu);
            menu->setProperty("kFixed", true);
            menu->setContentsMargins(popupMargins(menu, paint::Lift::Floating));
            menu->removeEventFilter(this);
            menu->installEventFilter(this);
        } else if (auto* combo = qobject_cast<QComboBox*>(widget)) {
            combo->removeEventFilter(this);
            combo->installEventFilter(this);
            passByWheel(combo);
        } else if (qobject_cast<QAbstractSpinBox*>(widget) != nullptr || qobject_cast<QAbstractSlider*>(widget) != nullptr) {
            if (qobject_cast<QScrollBar*>(widget) == nullptr) {
                widget->removeEventFilter(this);
                widget->installEventFilter(this);
                passByWheel(widget);
            }
        } else if (widget->inherits("QTipLabel")) {
            // The pointer may be over a tip's shadow: it must not take the mouse from what is under it.
            widget->setAttribute(Qt::WA_TransparentForMouseEvents);
            liftPopup(widget);
            const QMargins shadow = popupMargins(widget, paint::Lift::Tip);
            const int side = scaled(10) - scaled(5);
            widget->setContentsMargins(shadow + QMargins(side, 0, side, 0));
            widget->removeEventFilter(this);
            widget->installEventFilter(this);
        }
        QProxyStyle::polish(widget);
    }
    using QProxyStyle::polish;

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Wheel && scrollsInstead(qobject_cast<QWidget*>(watched))) {
            // Left unaccepted, so that the page under it gets it.
            event->ignore();
            return true;
        }
        if (auto* combo = qobject_cast<QComboBox*>(watched)) {
            return event->type() == QEvent::Paint && paintCutCombo(combo);
        }
        if (auto* menu = qobject_cast<QMenu*>(watched)) {
            if (event->type() == QEvent::Show) {
                placeMenu(menu);
                shadowOnWayland(menu, popupMargins(menu, paint::Lift::Floating));
            } else if (event->type() == QEvent::MouseButtonPress && isLifted(menu) &&
                       !menuBox(menu).contains(static_cast<QMouseEvent*>(event)->position().toPoint())) {
                // A press on the shadow is a press outside the menu.
                closeMenus();
                return true;
            }
        } else if (watched->inherits("QTipLabel") && (event->type() == QEvent::Show || event->type() == QEvent::Move)) {
            settleTip(static_cast<QWidget*>(watched));
        }
        return QProxyStyle::eventFilter(watched, event);
    }

    /// A field takes the focus by a click or the Tab key, not by the wheel that passes over it.
    static void passByWheel(QWidget* field)
    {
        if (field->focusPolicy() == Qt::WheelFocus) {
            field->setFocusPolicy(Qt::StrongFocus);
        }
    }

    /// On a page that scrolls, the wheel moves the page and never the value of a field it passes. A
    /// closed list of choices is never turned by it, wherever it stands, and a number only when it has
    /// the focus.
    static bool scrollsInstead(const QWidget* field)
    {
        if (qobject_cast<const QComboBox*>(field) != nullptr) {
            return true;
        }
        if (qobject_cast<const QAbstractSpinBox*>(field) != nullptr && !field->hasFocus()) {
            return true;
        }
        for (const QWidget* at = field; at != nullptr && !at->isWindow(); at = at->parentWidget()) {
            if (qobject_cast<const QAbstractScrollArea*>(at->parentWidget()) != nullptr) {
                return true;
            }
        }
        return false;
    }

    /// A choice too long for its box (a microphone's full name) ends in "..." with the whole of it
    /// in the tooltip, as a cut label does, instead of running under the arrow. A choice that fits
    /// is left to the usual painting.
    static bool paintCutCombo(QComboBox* combo)
    {
        static const char* const autoTip = "kComboTip";
        if (combo->isEditable()) {
            return false;
        }
        QStyle* style = combo->style();
        QStyleOptionComboBox opt;
        opt.initFrom(combo);
        opt.editable = false;
        opt.frame = combo->hasFrame();
        opt.subControls = QStyle::SC_All;
        opt.currentText = combo->currentText();
        opt.currentIcon = combo->itemIcon(combo->currentIndex());
        opt.iconSize = combo->iconSize();
        opt.textAlignment = Qt::AlignLeft | Qt::AlignVCenter;
        if (combo->view() != nullptr && combo->view()->isVisible()) {
            opt.state |= QStyle::State_On;
        }
        QRect field = style->subControlRect(QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxEditField, combo);
        if (!opt.currentIcon.isNull()) {
            field.setLeft(field.left() + opt.iconSize.width() + 4);
        }
        const int room = field.width() - 2;
        const bool cut = combo->fontMetrics().horizontalAdvance(opt.currentText) > room;
        // The tooltip follows the cut; one the app set itself is never touched.
        const bool tipIsOurs = combo->toolTip().isEmpty() || combo->property(autoTip).toBool();
        if (tipIsOurs) {
            const QString tip = cut ? plainTip(opt.currentText) : QString();
            if (combo->toolTip() != tip) {
                combo->setToolTip(tip);
            }
            combo->setProperty(autoTip, cut);
        }
        if (!cut) {
            return false;
        }
        opt.currentText = combo->fontMetrics().elidedText(opt.currentText, Qt::ElideRight, room);
        QStylePainter painter(combo);
        painter.drawComplexControl(QStyle::CC_ComboBox, opt);
        painter.drawControl(QStyle::CE_ComboBoxLabel, opt);
        return true;
    }

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                       const QWidget* widget) const override
    {
        switch (element) {
        case PE_FrameFocusRect:
            return;
        case PE_PanelMenu:
            floatingBox(painter, widget != nullptr ? widget->rect() : option->rect, widget, radius::card(),
                        paint::Lift::Floating);
            return;
        case PE_FrameMenu:
            // Qt clips the frame to the window's edge, which is the shadow's: the panel draws it.
            return;
        case PE_PanelTipLabel:
            floatingBox(painter, option->rect, widget, radius::control, paint::Lift::Tip);
            return;
        case PE_IndicatorCheckBox:
        case PE_IndicatorRadioButton: {
            const QString frozen = paint::forced(widget);
            const Qt::CheckState state = option->state.testFlag(State_NoChange) ? Qt::PartiallyChecked
                                         : option->state.testFlag(State_On)     ? Qt::Checked
                                                                                : Qt::Unchecked;
            paint::indicator(painter, QRectF(option->rect), element == PE_IndicatorRadioButton, state,
                             option->state.testFlag(State_MouseOver) || frozen == u"hover",
                             option->state.testFlag(State_Enabled));
            return;
        }
        default:
            QProxyStyle::drawPrimitive(element, option, painter, widget);
        }
    }

    void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                     const QWidget* widget) const override
    {
        if (element == CE_MenuItem) {
            if (const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option)) {
                drawMenuItem(*item, painter, widget);
                return;
            }
        }
        if (element == CE_PushButton && qobject_cast<const QPushButton*>(widget) != nullptr) {
            if (const auto* button = qstyleoption_cast<const QStyleOptionButton*>(option)) {
                paint::button(painter, option, widget, button->text);
                return;
            }
        }
        QProxyStyle::drawControl(element, option, painter, widget);
    }

    void drawComplexControl(ComplexControl control, const QStyleOptionComplex* option, QPainter* painter,
                            const QWidget* widget) const override
    {
        if (control == CC_ToolButton && isOurToolButton(widget)) {
            if (const auto* button = qstyleoption_cast<const QStyleOptionToolButton*>(option)) {
                paint::button(painter, option, widget, button->text);
                return;
            }
        }
        QProxyStyle::drawComplexControl(control, option, painter, widget);
    }

    QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& contents,
                           const QWidget* widget) const override
    {
        switch (type) {
        case CT_MenuItem:
            if (const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option)) {
                return menuItemSize(*item, contents, widget);
            }
            break;
        case CT_PushButton:
            if (const auto* button = qobject_cast<const QPushButton*>(widget)) {
                return paint::buttonSize(widget, button->text());
            }
            break;
        case CT_ToolButton:
            if (isOurToolButton(widget)) {
                const auto* button = qobject_cast<const QToolButton*>(widget);
                return paint::buttonSize(widget, button != nullptr ? button->text() : QString());
            }
            break;
        default:
            break;
        }
        return QProxyStyle::sizeFromContents(type, option, contents, widget);
    }

    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override
    {
        switch (metric) {
        case PM_MenuPanelWidth:
            return 1;
        case PM_MenuHMargin:
            return 0;
        case PM_MenuVMargin:
            return std::max(0, gap::small() - (gap::tight() / 2) - 1);
        case PM_SubMenuOverlap:
            return 1 + kSubmenuGap;
        case PM_IndicatorWidth:
        case PM_IndicatorHeight:
        case PM_ExclusiveIndicatorWidth:
        case PM_ExclusiveIndicatorHeight:
            return scaled(18);
        case PM_CheckBoxLabelSpacing:
        case PM_RadioButtonLabelSpacing:
            return scaled(10);
        case PM_SmallIconSize:
        case PM_ButtonIconSize:
            return size::icon();
        case PM_LayoutHorizontalSpacing:
        case PM_LayoutVerticalSpacing:
            return gap::related();
        case PM_LayoutLeftMargin:
        case PM_LayoutTopMargin:
        case PM_LayoutRightMargin:
        case PM_LayoutBottomMargin:
            return gap::groups();
        case PM_ToolTipLabelFrameWidth:
            return scaled(5) - 1;
        case PM_ScrollView_ScrollBarSpacing:
            return 0;
        default:
            return QProxyStyle::pixelMetric(metric, option, widget);
        }
    }
};

} // namespace

QStyle* createStyle()
{
    return new KStyle;
}

void openMenuOver(QMenu* menu, const QRect& from, bool rightEdges)
{
    menu->setProperty(kOpensOver, from);
    menu->setProperty(kRightEdges, rightEdges);
    menu->popup(from.topLeft());
}

} // namespace tk::ui::internal
