// SPDX-License-Identifier: MIT
#include "tk/ui/style.h"

#include "internal.h"
#include "paint.h"
#include "tk/ui/icons.h"

#include <QKeyEvent>
#include <QApplication>
#include <QComboBox>
#include <QAbstractSpinBox>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QLabel>
#include <QEvent>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QFontInfo>
#include <QLinearGradient>
#include <QPainter>
#include <QPalette>
#include <QRegularExpression>
#include <QStyle>
#include <QStyleHints>
#include <QTimer>
#include <QToolTip>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <map>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

constexpr qreal kFloorPt = 10.0;
constexpr qreal kScaleCap = 1.6;
constexpr qreal kSizeLeast = 1.0;
constexpr qreal kSizeMost = 1.5;
constexpr qreal kSmallFloorPt = 9.0;

struct State
{
    Config config{{QColor(0x1C, 0x71, 0xD8), QColor(0x62, 0xA0, 0xEA), {}}, Mood::Refined, {}, {}, {}, {}, {}};
    Tokens tokens = tokensFor(config.brand, config.mood, false);
    Theme theme = Theme::System;
    bool dark = false;
    qreal basePt = kFloorPt;
    qreal k = 1.0;
    qreal size = 1.0;      // the app's own size of text and controls
    qreal desktopPt = 0.0; // what the desktop asked for, before the floor and the app's size
    qreal appliedPt = 0.0; // what the application font was last set to here
    bool still = false;
    bool rescaling = false;
    bool keyboardLast = false; // the last press was a key, not the pointer
    bool movingKeyLast = false; // and that key moves the focus (Tab, an arrow), not Esc or a letter
    StyleNotifier* notifier = nullptr;
    struct Scope
    {
        Brand brand;
        Tokens tokens;
    };
    std::map<const QWidget*, Scope> scopes; // setScopedBrand, by the widget that holds the accent
};

State& state()
{
    static State s;
    return s;
}

bool systemIsDark()
{
    return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
}

void applyPalette()
{
    const Tokens& t = state().tokens;
    QPalette p;
    p.setColor(QPalette::Window, t.bg);
    p.setColor(QPalette::WindowText, t.text);
    p.setColor(QPalette::Base, t.input);
    p.setColor(QPalette::AlternateBase, t.panel);
    p.setColor(QPalette::Text, t.text);
    p.setColor(QPalette::Button, t.panel);
    p.setColor(QPalette::ButtonText, t.text);
    p.setColor(QPalette::BrightText, t.accentText);
    p.setColor(QPalette::Highlight, t.accentStrong);
    p.setColor(QPalette::HighlightedText, t.accentText);
    p.setColor(QPalette::Accent, t.accentStrong);
    p.setColor(QPalette::ToolTipBase, t.elevated);
    p.setColor(QPalette::ToolTipText, t.text);
    p.setColor(QPalette::PlaceholderText, t.faint);
    p.setColor(QPalette::Link, t.link);
    p.setColor(QPalette::LinkVisited, t.link);
    for (const QPalette::ColorRole role : {QPalette::Text, QPalette::ButtonText, QPalette::WindowText}) {
        p.setColor(QPalette::Disabled, role, t.faint);
    }
    QApplication::setPalette(p);
    // Tooltips keep a palette of their own, taken from the desktop's theme and not changed by the
    // application's: the box is drawn in the app's colours, so the words must be too, or a light
    // app on a dark desktop gets light words on a light box.
    QToolTip::setPalette(p);
}

// Replacing one application style sheet with another makes Qt work out every widget's style
// against both, several times over; clearing it first and then setting the new one is about
// three times quicker on a full window (163 to 45 ms) and draws the same pixels.
void setAppSheet()
{
    qApp->setStyleSheet(QString());
    qApp->setStyleSheet(internal::buildSheet());
}

// The app's tokens with the accent, its family and the link of `brand`: what a scope draws with.
Tokens scopedTokens(const Brand& brand)
{
    const State& s = state();
    Tokens t = s.tokens;
    Brand own = brand;
    own.redBrand = false;
    const Tokens other = tokensFor(own, s.config.mood, s.dark);
    t.accent = other.accent;
    t.accentStrong = other.accentStrong;
    t.accentHover = other.accentHover;
    t.accentPressed = other.accentPressed;
    t.accentSoft = other.accentSoft;
    t.accentText = other.accentText;
    t.link = other.link;
    return t;
}

void apply()
{
    State& s = state();
    s.dark = s.theme == Theme::Dark || (s.theme == Theme::System && systemIsDark());
    s.tokens = tokensFor(s.config.brand, s.config.mood, s.dark);
    if (s.config.adjustTokens) {
        s.config.adjustTokens(s.tokens);
    }
    for (auto& [widget, scope] : s.scopes) {
        scope.tokens = scopedTokens(scope.brand);
    }
    applyPalette();
    if (qApp != nullptr) {
        setAppSheet();
    }
    const auto widgets = QApplication::allWidgets();
    for (QWidget* widget : widgets) {
        // A label's links take their colour from the palette when its text is set, and keep it:
        // set again, they take the new theme's.
        if (auto* words = qobject_cast<QLabel*>(widget); words != nullptr && words->text().contains(u"<a "_s)) {
            const QString text = words->text();
            words->clear();
            words->setText(text);
        }
        widget->update();
    }
    if (s.notifier != nullptr) {
        Q_EMIT s.notifier->changed();
    }
}

void applyRoleFont(QWidget* widget);

void rescale()
{
    State& s = state();
    if (s.rescaling) {
        return;
    }
    s.rescaling = true;
    QFont base = QApplication::font();
    // The size the desktop asked for; a font given in pixels has no such size, so measure it.
    const qreal nowPt = base.pointSizeF() > 0 ? base.pointSizeF() : QFontInfo(base).pointSizeF();
    // The application font carries the size set here; any other size is news from the desktop.
    if (s.appliedPt <= 0.0 || std::abs(nowPt - s.appliedPt) > 0.01) {
        s.desktopPt = nowPt;
    }
    const TextScale scale = textScaleFor(s.desktopPt, s.size);
    s.appliedPt = scale.basePt;
    if (std::abs(nowPt - scale.basePt) > 0.01) {
        base.setPointSizeF(scale.basePt);
        QApplication::setFont(base);
    }
    const bool changed = !qFuzzyCompare(s.basePt, scale.basePt) || !qFuzzyCompare(s.k, scale.k);
    const qreal before = s.k;
    s.basePt = scale.basePt;
    s.k = scale.k;
    QToolTip::setFont(ui::font(Role::Small));
    const auto widgets = QApplication::allWidgets();
    for (QWidget* widget : widgets) {
        const QVariant role = widget->property("role");
        if (role.isValid()) {
            applyRoleFont(widget);
        }
    }
    if (changed && s.notifier != nullptr) {
        // Windows already built keep up: first every layout and fixed size, then the style
        // sheet, then the parts that work their sizes out from the font.
        internal::rescaleLayouts(before, s.k);
        setAppSheet();
        Q_EMIT s.notifier->scaleChanged();
        // Fonts and style rules reach some parts only when the event loop turns; sizes worked out
        // before that are asked for once more.
        QMetaObject::invokeMethod(s.notifier, [] { internal::relayoutAll(); }, Qt::QueuedConnection);
        QTimer::singleShot(0, s.notifier, [] { internal::relayoutAll(); });
    }
    s.rescaling = false;
}

class AppWatcher : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::ApplicationFontChange && watched == qApp) {
            rescale();
            return false;
        }
        if ((event->type() == QEvent::Polish || event->type() == QEvent::StyleChange) && watched->isWidgetType()) {
            // A style sheet's polish can put back the font a part had when it was first seen.
            const QVariant role = watched->property("role");
            if (role.isValid()) {
                auto* widget = static_cast<QWidget*>(watched);
                QMetaObject::invokeMethod(widget, [widget] { applyRoleFont(widget); }, Qt::QueuedConnection);
            }
            return false;
        }
        // A shortcut's key is taken as a shortcut before it is a key press: count it too.
        if (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride) {
            state().keyboardLast = true;
            switch (static_cast<QKeyEvent*>(event)->key()) {
            case Qt::Key_Tab:
            case Qt::Key_Backtab:
            case Qt::Key_Left:
            case Qt::Key_Right:
            case Qt::Key_Up:
            case Qt::Key_Down:
            case Qt::Key_Home:
            case Qt::Key_End:
            case Qt::Key_PageUp:
            case Qt::Key_PageDown:
                state().movingKeyLast = true;
                break;
            case Qt::Key_Shift:
            case Qt::Key_Control:
            case Qt::Key_Alt:
            case Qt::Key_Meta:
                // Held on the way to Shift+Tab: changes nothing yet.
                break;
            default:
                state().movingKeyLast = false;
                break;
            }
        } else if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::TouchBegin) {
            state().keyboardLast = false;
            state().movingKeyLast = false;
        }
        if (event->type() != QEvent::FocusIn || !watched->isWidgetType()) {
            return false;
        }
        const Qt::FocusReason reason = static_cast<QFocusEvent*>(event)->reason();
        if (reason == Qt::ActiveWindowFocusReason || reason == Qt::PopupFocusReason ||
            reason == Qt::MenuBarFocusReason) {
            return false;
        }
        // Qt moves the focus "by Tab" on its own too, when the part that had it is hidden (a
        // narrower window folding it away): the reason alone is not the keyboard. Only while the
        // keyboard was used last (2026-12-21: a ring on the rail after a click and a
        // resize, gone only by clicking elsewhere).
        // Nor after a key that moves nothing (Esc leaving a page, Enter, a letter): the part it
        // closed passes the focus on "by Tab" too (2026-12-21: a ring on the rail's Home
        // after Esc). A shortcut that gives a part the focus (Ctrl+K to a search) shows it.
        const bool visible =
            state().keyboardLast &&
            (reason == Qt::ShortcutFocusReason ||
             ((reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason) && state().movingKeyLast));
        // A number box hands the keyboard to the line inside it: its own edge reads the answer too.
        auto* part = static_cast<QWidget*>(watched);
        QWidget* holder = part->parentWidget();
        for (QWidget* field : {part, holder != nullptr && holder->focusProxy() == part ? holder : nullptr}) {
            if (field == nullptr) {
                continue;
            }
            const bool was = field->property("focusVisible").toBool();
            field->setProperty("focusVisible", visible);
            // Fields and drop-downs draw their focus from the style sheet, which reads the property
            // only when the part is polished: polish it again when the answer changes, keeping its
            // own font. A click shows no focus edge on them either, as on every other part: the
            // caret says where the typing goes (2026-12-21).
            const bool styled = qobject_cast<QComboBox*>(field) != nullptr || qobject_cast<QLineEdit*>(field) != nullptr ||
                                qobject_cast<QPlainTextEdit*>(field) != nullptr ||
                                qobject_cast<QAbstractSpinBox*>(field) != nullptr;
            if (styled && visible != was) {
                const bool ownFont = field->testAttribute(Qt::WA_SetFont);
                const QFont kept = field->font();
                field->style()->unpolish(field);
                field->style()->polish(field);
                if (ownFont) {
                    field->setFont(kept);
                }
            }
        }
        return false;
    }
};

QString toneName(Tone tone)
{
    switch (tone) {
    case Tone::Text:
        return u"text"_s;
    case Tone::Muted:
        return u"muted"_s;
    case Tone::Faint:
        return u"faint"_s;
    case Tone::Accent:
        return u"accent"_s;
    case Tone::AccentText:
        return u"accentText"_s;
    case Tone::Link:
        return u"link"_s;
    case Tone::Success:
        return u"success"_s;
    case Tone::Warning:
        return u"warning"_s;
    case Tone::Danger:
        return u"danger"_s;
    case Tone::Info:
        return u"info"_s;
    case Tone::White:
        return u"white"_s;
    }
    return {};
}

} // namespace

void init(QApplication& app, const Config& config)
{
    State& s = state();
    s.config = config;
    if (s.notifier == nullptr) {
        s.notifier = new StyleNotifier(&app);
        QApplication::setStyle(internal::createStyle());
        app.installEventFilter(new AppWatcher(&app));
        internal::installFocusRing(app);
        QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, &app, [] { apply(); });
    }
    rescale();
    apply();
}

void setTheme(Theme theme)
{
    state().theme = theme;
    QStyleHints* hints = QGuiApplication::styleHints();
    if (theme == Theme::System) {
        hints->unsetColorScheme();
    } else {
        hints->setColorScheme(theme == Theme::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    }
    apply();
}

Theme theme()
{
    return state().theme;
}

bool isDark()
{
    return state().dark;
}

void setConfig(const Config& config)
{
    const bool moodChanged = config.mood != state().config.mood;
    state().config = config;
    apply();
    if (moodChanged && state().notifier != nullptr) {
        rescale();
        Q_EMIT state().notifier->scaleChanged();
    }
}

const Config& config()
{
    return state().config;
}

const Tokens& tokens()
{
    return state().tokens;
}

QColor color(Tone tone)
{
    return color(tone, nullptr);
}

void setScopedBrand(QWidget* scope, const Brand& brand)
{
    if (scope == nullptr) {
        return;
    }
    State& s = state();
    if (!brand.brand.isValid()) {
        if (s.scopes.erase(scope) > 0) {
            scope->update();
        }
        return;
    }
    if (!scope->property("tkScoped").toBool()) {
        scope->setProperty("tkScoped", true);
        QObject::connect(scope, &QObject::destroyed, [scope] { state().scopes.erase(scope); });
    }
    s.scopes.insert_or_assign(scope, State::Scope{brand, scopedTokens(brand)});
    // The scope and everything drawn over it paint again, in the new colours.
    scope->update();
}

const Tokens& tokens(const QWidget* widget)
{
    const State& s = state();
    if (!s.scopes.empty()) {
        for (const QWidget* w = widget; w != nullptr; w = w->isWindow() ? nullptr : w->parentWidget()) {
            if (const auto it = s.scopes.find(w); it != s.scopes.end()) {
                return it->second.tokens;
            }
        }
    }
    return s.tokens;
}

QColor color(Tone tone, const QWidget* widget)
{
    const Tokens& t = tokens(widget);
    switch (tone) {
    case Tone::Text:
        return t.text;
    case Tone::Muted:
        return t.muted;
    case Tone::Faint:
        return t.faint;
    case Tone::Accent:
        return t.accent;
    case Tone::AccentText:
        return t.accentText;
    case Tone::Link:
        return t.link;
    case Tone::Success:
        return t.success;
    case Tone::Warning:
        return t.warning;
    case Tone::Danger:
        return t.danger;
    case Tone::Info:
        return t.info;
    case Tone::White:
        return {255, 255, 255};
    }
    return t.text;
}

StyleNotifier* notifier()
{
    return state().notifier;
}

TextScale textScaleFor(qreal desktopPt, qreal size)
{
    const qreal desktop = std::max(desktopPt, kFloorPt);
    const qreal k = std::min(desktop / kFloorPt * std::clamp(size, kSizeLeast, kSizeMost), kScaleCap);
    // Text grows with the scale, and is never smaller than the desktop asked for.
    return {std::max(desktop, kFloorPt * k), k};
}

void setTextSize(qreal size)
{
    State& s = state();
    const qreal wanted = std::clamp(size, kSizeLeast, kSizeMost);
    if (qFuzzyCompare(wanted, s.size)) {
        return;
    }
    s.size = wanted;
    if (s.notifier != nullptr) {
        rescale();
    }
}

qreal textSize()
{
    return state().size;
}

const QList<qreal>& textSizeChoices()
{
    static const QList<qreal> choices = {1.0, 1.1, 1.25, 1.5};
    return choices;
}

qreal rolePointSize(Role role, qreal basePt, Mood mood)
{
    switch (role) {
    case Role::Display:
        return basePt * (mood == Mood::Stage ? 2.3 : 2.2);
    case Role::Title:
        return basePt * (mood == Mood::Stage ? 2.7 : 1.7);
    case Role::Heading:
        return basePt * 1.25;
    case Role::Body:
    case Role::BodyStrong:
        return basePt;
    case Role::Small:
    case Role::Label:
    case Role::Mono:
        return std::max(basePt * 0.9, kSmallFloorPt);
    }
    return basePt;
}

qreal textScale()
{
    return state().k;
}

int scaled(qreal px)
{
    return qRound(px * state().k);
}

namespace gap {
int tight() { return scaled(2); }
int small() { return scaled(4); }
int related() { return scaled(8); }
int items() { return scaled(12); }
int groups() { return scaled(16); }
int sections() { return scaled(24); }
} // namespace gap

namespace pad {
int list() { return scaled(8); }
int row() { return scaled(12); }
int control() { return scaled(14); }
int card() { return scaled(20); }
int panel() { return scaled(20); }
int sheet() { return scaled(24); }
int page() { return scaled(28); }
} // namespace pad

namespace size {
int control() { return scaled(32); }
int controlSmall() { return scaled(26); }
int controlLarge() { return scaled(40); }
int row() { return scaled(40); }
int icon() { return scaled(16); }
int iconNav() { return scaled(18); }
int iconMedium() { return scaled(20); }
int iconLarge() { return scaled(28); }
int railOpen() { return scaled(config().railWidth.value_or(232)); }
int railFolded() { return scaled(60); }
int sheetSmall() { return scaled(480); }
int sheetMedium() { return scaled(560); }
int sheetLarge() { return scaled(720); }
} // namespace size

namespace radius {
int card()
{
    return state().config.mood == Mood::Stage ? 10 : 12;
}
qreal button(int height)
{
    return state().config.mood == Mood::Stage ? height / 2.0 : control;
}
qreal field(int height)
{
    return button(height);
}
} // namespace radius

QFont font(Role role)
{
    const State& s = state();
    const bool stage = s.config.mood == Mood::Stage;
    QFont f = role == Role::Mono ? QFontDatabase::systemFont(QFontDatabase::FixedFont) : QApplication::font();
    f.setPointSizeF(rolePointSize(role, s.basePt, s.config.mood));
    const QFont::Weight strong = stage ? QFont::Bold : QFont::DemiBold;
    switch (role) {
    case Role::Display:
    case Role::Title:
        f.setWeight(strong);
        if (stage) {
            f.setLetterSpacing(QFont::AbsoluteSpacing, -0.035 * QFontInfo(f).pixelSize());
        }
        break;
    case Role::Heading:
    case Role::BodyStrong:
    case Role::Label:
        f.setWeight(strong);
        break;
    case Role::Body:
    case Role::Small:
    case Role::Mono:
        f.setWeight(QFont::Normal);
        break;
    }
    return role == Role::Display ? numeric(f) : f;
}

QFont numeric(QFont font)
{
    font.setFeature(QFont::Tag("tnum"), 1);
    return font;
}

namespace {

void applyRoleFont(QWidget* widget)
{
    QFont f = font(static_cast<Role>(widget->property("role").toInt()));
    if (widget->property("strong").toBool()) {
        f.setWeight(font(Role::BodyStrong).weight());
    }
    const QFont wanted = widget->property("numeric").toBool() ? numeric(f) : f;
    if (widget->font() != wanted || !widget->testAttribute(Qt::WA_SetFont)) {
        widget->setFont(wanted);
    }
}

} // namespace

void setStrong(QWidget* widget, bool strong)
{
    widget->setProperty("strong", strong);
    applyRoleFont(widget);
}

void setRole(QWidget* widget, Role role)
{
    widget->setProperty("role", static_cast<int>(role));
    applyRoleFont(widget);
    if (role == Role::Label) {
        setTone(widget, Tone::Muted);
    }
}

void setTone(QWidget* widget, Tone tone)
{
    if (widget->property("tone").toString() == toneName(tone)) {
        return;
    }
    widget->setProperty("tone", toneName(tone));
    const bool ownFont = widget->testAttribute(Qt::WA_SetFont);
    const QFont kept = widget->font();
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    if (ownFont) {
        widget->setFont(kept);
    }
}

bool showsFocusRing(const QWidget* widget)
{
    return widget->hasFocus() && widget->property("focusVisible").toBool();
}

void setAnimationsOff(bool off)
{
    state().still = off;
}

int duration(int ms)
{
    if (state().still || qApp == nullptr) {
        return 0;
    }
    return QApplication::style()->styleHint(QStyle::SH_Widget_Animation_Duration) > 0 ? ms : 0;
}

QString titleWithApp(const QString& title)
{
    const QString app = QGuiApplication::applicationDisplayName();
    return app.isEmpty() || title.endsWith(app) ? title : title + u" - "_s + app;
}

int shadowReach()
{
    return 28;
}

void paintShadow(QPainter* painter, const QRectF& box, qreal corner)
{
    paint::shadow(painter, box, corner, paint::Lift::Floating);
}

QMargins shadowMargins()
{
    return paint::shadowMargins(paint::Lift::Floating);
}

void paintWash(QPainter* painter, const QWidget* page)
{
    const Tokens& t = state().tokens;
    if (!t.washTop.isValid()) {
        return;
    }
    const int reach = scaled(220);
    QLinearGradient wash(0, 0, 0, reach);
    wash.setColorAt(0, t.washTop);
    wash.setColorAt(1, t.bg);
    painter->fillRect(QRect(0, 0, page->width(), reach), wash);
}

namespace internal {

void setStill(bool still)
{
    state().still = still;
}

bool isStill()
{
    return state().still || duration(1) == 0;
}

bool keyboardWasLast()
{
    return state().keyboardLast;
}

bool isWaitStill()
{
    return state().still;
}

namespace {

QString rgba(const QColor& c)
{
    return u"rgba(%1, %2, %3, %4)"_s.arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

const QString kSheet = uR"(
QLabel[tone="text"] { color: {{text}}; }
QLabel[tone="muted"] { color: {{muted}}; }
QLabel[tone="faint"] { color: {{faint}}; }
QLabel[tone="accent"] { color: {{accent}}; }
QLabel[tone="link"] { color: {{link}}; }
QLabel[tone="success"] { color: {{success}}; }
QLabel[tone="warning"] { color: {{warning}}; }
QLabel[tone="danger"] { color: {{danger}}; }
QLabel[tone="info"] { color: {{info}}; }
QLabel[tone="white"] { color: #ffffff; }
QLabel:disabled { color: {{faint}}; }
QFrame#hairline { background: {{border}}; border: 0; }
tk--ui--Sheet QFrame#hairline, QMenu QFrame#hairline { background: {{borderRaised}}; }

QScrollArea { border: 0; background: transparent; }
QScrollArea > QWidget > QWidget { background: transparent; }
QScrollBar:vertical { width: <<12>>px; background: transparent; margin: 0; }
QScrollBar:horizontal { height: <<12>>px; background: transparent; margin: 0; }
QScrollBar::handle { background: {{outline}}; margin: <<3>>px; border-radius: <<3>>px; }
QScrollBar::handle:hover, QScrollBar::handle:pressed { background: {{muted}}; }
QScrollBar::handle:vertical { min-height: <<32>>px; }
QScrollBar::handle:horizontal { min-width: <<32>>px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; border: 0; background: none; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }

QLineEdit, QPlainTextEdit, QComboBox {
    background: {{fieldFill}}; color: {{text}}; border: 1px solid {{outline}};
    selection-background-color: {{accentStrong}}; selection-color: {{accentText}};
}
QLineEdit, QComboBox { border-radius: [[fieldRadius]]px; padding: 0 [[fieldPad1]]px; min-height: [[fieldInner1]]px; }
QPlainTextEdit { border-radius: 8px; padding: <<7>>px [[areaPad1]]px; }
QLineEdit:hover, QPlainTextEdit:hover, QComboBox:hover,
QLineEdit[kstate="hover"], QComboBox[kstate="hover"] { border-color: {{muted}}; }
QLineEdit[focusVisible="true"]:focus, QComboBox[focusVisible="true"]:focus,
QLineEdit[kstate="focus"], QComboBox[kstate="focus"] {
    border: 2px solid {{focus}}; padding: 0 [[fieldPad2]]px; min-height: [[fieldInner2]]px;
}
QPlainTextEdit[focusVisible="true"]:focus { border: 2px solid {{focus}}; padding: <<6>>px [[areaPad2]]px; }
QLineEdit:read-only { border: 0; background: {{fill}}; padding: 0 [[fieldPad0]]px; min-height: [[fieldInner0]]px; }
QLineEdit[state="error"], QComboBox[state="error"] {
    border: 2px solid {{danger}}; padding: 0 [[fieldPad2]]px; min-height: [[fieldInner2]]px;
}
QPlainTextEdit[state="error"] { border: 2px solid {{danger}}; padding: <<6>>px [[areaPad2]]px; }
QLineEdit:disabled, QPlainTextEdit:disabled, QComboBox:disabled {
    border: 1px solid {{track}}; background: transparent; color: {{faint}};
}
QLineEdit { padding: 0 [[linePad1]]px; }
QLineEdit[focusVisible="true"]:focus, QLineEdit[kstate="focus"], QLineEdit[state="error"] { padding: 0 [[linePad2]]px; }
QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: center right; width: [[comboArrow]]px; border: 0; }
QComboBox::down-arrow { image: url({{chevron}}); width: <<16>>px; height: <<16>>px; }
QComboBox::down-arrow:disabled { image: url({{chevronOff}}); }
QAbstractSpinBox {
    background: {{fieldFill}}; color: {{text}}; border: 1px solid {{outline}}; border-radius: [[fieldRadius]]px;
    padding: 0 <<24>>px 0 [[fieldPad1]]px; min-height: [[fieldInner1]]px; max-height: [[fieldInner1]]px;
    selection-background-color: {{accentStrong}}; selection-color: {{accentText}};
}
QAbstractSpinBox:hover { border-color: {{muted}}; }
QAbstractSpinBox[focusVisible="true"]:focus {
    border: 2px solid {{focus}}; padding: 0 <<23>>px 0 [[fieldPad2]]px; min-height: [[fieldInner2]]px; max-height: [[fieldInner2]]px;
}
QAbstractSpinBox[state="error"] {
    border: 2px solid {{danger}}; padding: 0 <<23>>px 0 [[fieldPad2]]px; min-height: [[fieldInner2]]px;
    max-height: [[fieldInner2]]px;
}
QAbstractSpinBox:disabled { border: 1px solid {{track}}; background: transparent; color: {{faint}}; }
QAbstractSpinBox::up-button, QAbstractSpinBox::down-button {
    subcontrol-origin: border; width: <<20>>px; border: 0; border-radius: <<4>>px; background: transparent;
}
QAbstractSpinBox::up-button { subcontrol-position: top right; margin: <<3>>px <<3>>px 0 0; }
QAbstractSpinBox::down-button { subcontrol-position: bottom right; margin: 0 <<3>>px <<3>>px 0; }
QAbstractSpinBox::up-button:hover, QAbstractSpinBox::down-button:hover { background: {{fill}}; }
QAbstractSpinBox::up-arrow { image: url({{chevronUp}}); width: <<12>>px; height: <<12>>px; }
QAbstractSpinBox::down-arrow { image: url({{chevron}}); width: <<12>>px; height: <<12>>px; }
QAbstractSpinBox::up-arrow:disabled, QAbstractSpinBox::up-arrow:off { image: url({{chevronUpOff}}); }
QAbstractSpinBox::down-arrow:disabled, QAbstractSpinBox::down-arrow:off { image: url({{chevronOff}}); }
QComboBox QAbstractItemView {
    background: {{elevated}}; color: {{text}}; border: 1px solid {{borderRaised}}; border-radius: [[cardRadius]]px;
    padding: <<4>>px; outline: 0;
}
QComboBox QAbstractItemView[square="true"] { border-radius: 0; }
QTableView { background: transparent; border: 0; outline: 0; }
)"_s;

} // namespace

QString buildSheet()
{
    const Tokens& t = state().tokens;
    QString s = kSheet;
    const auto put = [&s](QStringView name, const QColor& c) {
        s.replace(u"{{"_s + name + u"}}"_s, c.alpha() < 255 ? rgba(c) : c.name());
    };
    put(u"text", t.text);
    put(u"muted", t.muted);
    put(u"faint", t.faint);
    put(u"accentStrong", t.accentStrong);
    put(u"accentText", t.accentText);
    put(u"accent", t.accent);
    put(u"link", t.link);
    put(u"success", t.success);
    put(u"warning", t.warning);
    put(u"danger", t.danger);
    put(u"info", t.info);
    put(u"borderRaised", t.borderRaised);
    put(u"border", t.border);
    put(u"outline", t.outline);
    put(u"track", t.track);
    put(u"focus", t.focus);
    put(u"fieldFill", t.fieldFill);
    put(u"fill", t.fill);
    put(u"elevated", t.elevated);
    s.replace(u"{{chevron}}"_s, icons::tintedFile(u"chevron-down"_s, t.muted));
    s.replace(u"{{chevronOff}}"_s, icons::tintedFile(u"chevron-down"_s, mix(t.bg, t.faint, 0.55)));
    s.replace(u"{{chevronUp}}"_s, icons::tintedFile(u"chevron-up"_s, t.muted));
    s.replace(u"{{chevronUpOff}}"_s, icons::tintedFile(u"chevron-up"_s, mix(t.bg, t.faint, 0.55)));

    const bool stage = t.mood == Mood::Stage;
    const int height = size::control();
    const int padX = stage ? pad::control() : scaled(10);
    const auto number = [&s](QStringView name, int value) {
        s.replace(u"[["_s + name + u"]]"_s, QString::number(value));
    };
    // More than half the height, and the corners would be drawn square.
    number(u"fieldRadius", static_cast<int>(radius::field(height)));
    number(u"cardRadius", radius::card());
    number(u"fieldPad0", padX);
    // A line edit keeps two pixels of its own beside its text.
    number(u"linePad1", padX - 3);
    number(u"linePad2", padX - 4);
    // The arrow stands as far from the edge as the text does from the other.
    number(u"comboArrow", scaled(16) + (2 * (padX - scaled(3))));
    number(u"fieldPad1", padX - 1);
    number(u"fieldPad2", padX - 2);
    number(u"fieldInner0", height);
    number(u"fieldInner1", height - 2);
    number(u"fieldInner2", height - 4);
    number(u"areaPad1", scaled(10) - 1);
    number(u"areaPad2", scaled(10) - 2);

    static const QRegularExpression scaledNumber(u"<<([0-9.]+)>>"_s);
    QString out;
    qsizetype from = 0;
    auto it = scaledNumber.globalMatch(s);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        out += QStringView(s).mid(from, m.capturedStart() - from);
        out += QString::number(scaled(m.captured(1).toDouble()));
        from = m.capturedEnd();
    }
    out += QStringView(s).mid(from);
    return out;
}

} // namespace internal

Qt::FocusReason focusReasonNow()
{
    return internal::keyboardWasLast() ? Qt::ShortcutFocusReason : Qt::OtherFocusReason;
}

} // namespace tk::ui
