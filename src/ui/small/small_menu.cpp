#include "ui/small/small_menu.h"

#include "core/settings/settings.h"
#include "tk/ui/overlays.h"
#include "tk/ui/sliders.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QActionGroup>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMenu>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>

#include <array>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Settings;
using Look = Settings::Visualizer;

namespace {

constexpr int kPanelWidth = 290;

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::SmallMenu", text);
}

/// Changes one of the choices.
template <typename Change>
void change(Settings& settings, Change change)
{
    Settings::SmallPlayer small = settings.smallPlayer();
    change(small);
    settings.setSmallPlayer(small);
}

void openSeeThrough(Settings& settings, QToolButton* button)
{
    using namespace tk::ui;
    auto* menu = new QMenu(button);
    menu->setObjectName(u"seeThrough"_s);
    QObject::connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    auto* body = new QWidget;
    body->setFixedWidth(scaled(kPanelWidth));
    auto* line = new LineSlider(words("How much shows through"));
    line->setObjectName(u"clearLine"_s);
    line->setRange(0, Settings::kMostClear);
    line->setValue(settings.smallPlayer().clear);
    QObject::connect(line, &QSlider::valueChanged, body, [&settings](int clear) {
        change(settings, [clear](Settings::SmallPlayer& small) { small.clear = clear; });
    });
    auto* row = new QHBoxLayout;
    row->setSpacing(gap::related());
    row->addWidget(label(words("Solid"), Role::Small, Tone::Muted));
    row->addWidget(line, 1);
    row->addWidget(label(words("Clear"), Role::Small, Tone::Muted));
    auto* column = new QVBoxLayout(body);
    column->setContentsMargins(gap::groups(), gap::items(), gap::groups(), gap::items());
    column->setSpacing(gap::items());
    column->addWidget(label(words("See-through"), Role::BodyStrong));
    column->addLayout(row);
    column->addWidget(label(words("Solid again while the pointer is over it."), Role::Small, Tone::Muted));
    auto* content = new QWidgetAction(menu);
    content->setDefaultWidget(body);
    menu->addAction(content);
    popUnder(menu, button);
}

void addLooks(QMenu* menu, Settings& settings)
{
    constexpr std::array kLooks{
        std::pair{Look::Mirror, QT_TRANSLATE_NOOP("olivia::ui::SmallMenu", "Mirror")},
        std::pair{Look::Bars, QT_TRANSLATE_NOOP("olivia::ui::SmallMenu", "Bars")},
        std::pair{Look::Wave, QT_TRANSLATE_NOOP("olivia::ui::SmallMenu", "Wave")},
        std::pair{Look::Off, QT_TRANSLATE_NOOP("olivia::ui::SmallMenu", "Off")},
    };
    tk::ui::addMenuHeading(menu, words("Visualizer"));
    auto* group = new QActionGroup(menu);
    for (const auto& [look, name] : kLooks) {
        QAction* item = menu->addAction(words(name));
        item->setCheckable(true);
        item->setChecked(settings.smallPlayer().look == look);
        group->addAction(item);
        QObject::connect(item, &QAction::triggered, menu, [&settings, chosen = look] {
            change(settings, [chosen](Settings::SmallPlayer& small) { small.look = chosen; });
        });
    }
}

} // namespace

bool canStayOnTop()
{
    return !QGuiApplication::platformName().startsWith("wayland"_L1);
}

void openSmallMenu(Settings& settings, QToolButton* button)
{
    using tk::ui::addMenuItem;
    auto* menu = new QMenu(button);
    menu->setObjectName(u"smallMenu"_s);
    QObject::connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    const Settings::SmallPlayer now = settings.smallPlayer();
    const auto flip = [&settings, menu](QAction* item, bool Settings::SmallPlayer::* flag) {
        QObject::connect(item, &QAction::triggered, menu, [&settings, flag] {
            change(settings, [flag](Settings::SmallPlayer& small) { small.*flag = !(small.*flag); });
        });
    };
    flip(addMenuItem(menu, u"minus"_s, words("Slim")), &Settings::SmallPlayer::slim);
    flip(addMenuItem(menu, u"list-music"_s, now.upNext ? words("Hide Up next") : words("Show Up next")),
         &Settings::SmallPlayer::upNext);
    flip(addMenuItem(menu, u"mic-vocal"_s, now.lyrics ? words("Hide the lyrics line") : words("Lyrics line")),
         &Settings::SmallPlayer::lyrics);
    QObject::connect(addMenuItem(menu, u"eye"_s, words("See-through...")), &QAction::triggered, button,
                     [&settings, button] { openSeeThrough(settings, button); });
    menu->addSeparator();
    addLooks(menu, settings);
    menu->addSeparator();
    const auto addSwitch = [menu, flip](const QString& text, bool on, bool Settings::SmallPlayer::* flag) {
        QAction* item = menu->addAction(text);
        item->setCheckable(true);
        item->setChecked(on);
        flip(item, flag);
    };
    if (canStayOnTop()) {
        addSwitch(words("Stay on top"), now.onTop, &Settings::SmallPlayer::onTop);
    }
    addSwitch(words("Hide the controls at rest"), now.rests, &Settings::SmallPlayer::rests);
    if (!canStayOnTop()) {
        // The desktop keeps this to itself there; its own menu has it.
        tk::ui::addMenuHeading(menu, words("To keep it on top: Alt+F3 or Alt+Space"));
    }
    tk::ui::popUnder(menu, button);
}

} // namespace olivia::ui
