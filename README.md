# ktechpit-style

The shared look and behaviour of Ktechpit's Qt desktop apps: colour roles, text sizes that
follow the desktop's font, spacing, corners, and the common parts (buttons, fields, lists,
tables, cards, sheets, menus, toasts, empty states, progress) drawn in every state. Each app
supplies its own colour and picks one of two moods; everything else comes from here, so every
app looks and behaves alike.

Qt 6.11, Widgets, C++20. MIT licence.

## What is in it

- `ktechpit_style` (CMake target `ktechpit::style`): the static library, namespace `tk::ui`.
- `ktechpit_style_testing` (`ktechpit::style_testing`): checks an app can run in its own UI
  tests: buttons that do nothing, icon buttons with no tooltip, fields with no name, clipped
  or overlapping parts, overlays with no Close.
- `ktechpit-style-gallery`: a window with every part in every state, with switches for theme,
  mood, app colour and text size.

## Add it to an app

Pulled into each app as a git subtree:

```
git subtree add --prefix src/modules/ktechpit-style git@github.com:keshavbhatt/ktechpit-style.git <tag> --squash
```

Then in the app's CMake:

```cmake
add_subdirectory(src/modules/ktechpit-style)
target_link_libraries(myapp PRIVATE ktechpit::style)
```

The gallery and the tests are built only when this repository is the top-level project.

The module uses Qt's private GUI part (for popup shadows on Wayland), which on Linux needs the
XKB keyboard library at build time: add `libxkbcommon-dev` to the CI's packages and to the
snap's `build-packages`.

## Set it up in main

```cpp
#include "tk/ui/ui.h"

int main(int argc, char** argv)
{
    QApplication app(argc, argv);

    tk::ui::Config config;
    config.appName = u"Invoice Desk"_s;
    config.brand.brand = QColor(0x0F7F5F);
    config.mood = tk::ui::Mood::Refined;
    tk::ui::init(app, config);

    MainWindow window;
    window.show();
    return app.exec();
}
```

`init` installs the style, the palette and the fonts, and follows the desktop's light or dark
setting and its text size from then on. Nothing else is needed for the standard look.

### The app's colour

`config.brand.brand` is the one colour an app chooses. The filled button, links, the selected
row, the focus ring and the progress bar are all worked out from it, separately for light and
dark, so that text on them stays readable. Two optional fields:

- `brandOnDark`: a lighter version to start from in dark themes, when the worked-out one is
  not the shade wanted.
- `redBrand`: when the app's colour is close to red, errors are shown in magenta so they are
  never mistaken for it. This is decided from the colour; set it to override.

### The mood

- `Mood::Refined`: calm, at home on the desktop. The default.
- `Mood::Stage`: for media apps: a near-black page in dark, heavier titles, pill-shaped
  buttons and fields.

### Light and dark

The desktop's setting is followed while the app runs. To let the user override it:

```cpp
tk::ui::setTheme(tk::ui::Theme::Dark);   // or Light, or System
```

Parts repaint on their own. Code that keeps a colour of its own listens to
`tk::ui::notifier()`.

### Size of text and controls

Text and layout follow the size set on the desktop: `k = max(desktop pt, 10) / 10`, and every
size and gap is multiplied by `k`. On top of that the app has one setting of its own, a
multiplier of 100%, 110%, 125% or 150%. 100% is the desktop's size. The result is capped:
`k = min(max(desktop pt, 10) / 10 x size, 1.6)`, so 150% on a 13 pt desktop gives 1.6.

```cpp
tk::ui::setTextSize(1.25);               // 1.0, 1.1, 1.25 or 1.5
const qreal size = tk::ui::textSize();
```

Both the desktop's size and this setting apply at once to windows that are already open:
gaps, margins and fixed sizes of every layout follow, so nothing has to be rebuilt or
restarted. Code that keeps a size of its own listens to `notifier()->scaleChanged`.

The module stores nothing. The app hands the stored values over after `init`, and gets the
user's choices back through two hooks:

```cpp
tk::ui::Config config;
config.storeTheme = [&settings](tk::ui::Theme theme) { settings.setValue("theme", int(theme)); };
config.storeTextSize = [&settings](qreal size) { settings.setValue("textSize", size); };
tk::ui::init(app, config);
tk::ui::setTheme(tk::ui::Theme(settings.value("theme", 0).toInt()));
tk::ui::setTextSize(settings.value("textSize", 1.0).toDouble());
```

The hooks are called by the Settings sheet's Appearance page (below), which is where the
user changes both.

**Coming from a zoom setting.** An app that set `QT_SCALE_FACTOR` from a stored value at
startup drops that code: the environment variable needs a restart, blurs one-pixel lines at
fractional steps, and goes around the 10 pt floor and the 1.6 cap. Map the stored value to
the multiplier instead: 0.9 and 1.0 become 1.0 (there is no step under 100%), and larger
values go to the nearest of 1.1, 1.25 and 1.5.

### Popups and their shadows

Menus, tooltips, list popups and toasts float on a soft drop shadow. The shadow is drawn
inside the popup's own window, which needs windows with see-through parts. Qt has no call
that tells whether the desktop can show those, so the module decides: yes on Wayland,
Windows and macOS; on X11 only while a compositor is running (asked through libxcb when the
module is built with it). Where it cannot, popups keep a square one-pixel edge. To decide
yourself, set `Config::popupShadows` to `true` or `false`.

The room for the shadow does not move a popup: a menu's box opens where the menu was asked
to, and a click on the shadow closes the menu like a click outside.

## Sheets, not dialog windows

Questions, forms and messages open as a sheet inside the window (`tk::ui::Sheet`), never as
a window of their own. One exception: opening and saving files, and printing, use the
system's own dialogs (`QFileDialog`, `QPrintDialog`, `QPrintPreviewDialog`,
`QPageSetupDialog`), because the desktop's file chooser and print dialog know the user's
places, portals and printers.

`scripts/ui_lint.py <dir>` reports any other dialog window: a class derived from `QDialog`,
a `QDialog` made in place, `QMessageBox`, `QInputDialog`, `QProgressDialog`, `QErrorMessage`,
`QWizard`, `QColorDialog` and `QFontDialog`. A line that must keep one ends in
`// ui_lint: dialog allowed: <why>`. In tests, `tk::ui::testing::dialogWindows()` lists
dialog windows that are open.

## The sheets every app shares

`tk/ui/shared.h` has the sheets every app needs, laid out and worded once. The app fills
them with its own content and connects what they ask for.

```cpp
auto* settings = new tk::ui::SettingsSheet;
SettingsPage* general = settings->addPage(u"settings"_s, tr("General"));
SettingsSection* start = general->addSection(tr("Start"));
Switch* tray = start->addSwitch(tr("Keep running in the tray"), tr("Reminders still arrive."));
start->addFields({Field::combo(tr("Language"), languages)});
settings->addAppearancePage();           // theme, and the size of text and controls
settings->open(window);
```

- **SettingsSheet**: pages in a list at the left, a search that narrows every page to the
  rows that match, and one button, Close, beside "Changes are saved as you make them." The
  app connects each control and saves as it changes. `addAppearancePage()` gives the page
  every app has.
- **WhatsNewSheet**: takes a list of `Release`, newest first; a list in the title row picks
  older versions. A release is either items with an icon, a title and a line of text, or
  what the app's changelog says: its opening line (`intro`) and its groups ("Added",
  "Fixed"), each a list of sentences without icons.
- **AboutSheet**: takes an `AboutInfo` (name, version, the app's icon, link buttons, other
  apps), with an optional promise under the name (`line`), who made the app (`madeBy`) and a
  Credits link in the foot (`legalNotices`). It emits `whatsNewRequested`,
  `reportRequested`, `shortcutsRequested`, `legalNoticesRequested` and `linkActivated(url)`;
  the app opens the sheet or the address.
- **ShortcutSheet**: Keyboard shortcuts. Takes groups of `ShortcutRow` (an id, the name, the
  keys in portable text: `"Enter|F2"` for either key) and the id of the group to show first;
  a search field in the title row narrows the list, and the sheet keeps its height while it
  does. `tipWithKeys(name, keys)` writes the same keys in a tooltip.
- **ReportSheet**: one field for what happened, and a box that shows exactly what is sent
  with the report (`reportDetails()` gives the usual lines). It sends nothing itself:
  `openPageRequested(report)` hands the text to the app.
- **DropArea**: makes the whole window a drop target. The app gives a function that looks at
  what is held over the window and answers with a `DropVerdict`: whether it takes it, a
  title ("Drop to add 2 PDFs") and a note (what will be left out, or what the app does
  take). Nothing shows until files are held over the window; `dropped` and `refused` tell
  what was let go.

## Long or slow work

`ProgressLine` can show that a job is alive while its bar grows too slowly to see:
`setRing(true)` puts a ring beside the words, `setSweep(true)` runs a slow band along the
bar (not shown when animations are off). `setRate()` adds a rate after the count
("3.2 of 574 MB · 26 kB/s"), and `aboutDuration(seconds)` turns a time into words such as
"about 6 hours". None of these is on by default.

## Using the parts

```cpp
using namespace tk::ui;

QPushButton* save = button(u"Save invoice"_s, Kind::Primary);
Field* customer = Field::line(u"Customer"_s, u"Name or company"_s);

auto* row = new QHBoxLayout;
row->setSpacing(gap::related());
```

Sizes and gaps come from `gap::`, `pad::`, `size::` and `scaled()`, never from raw numbers:
they grow with the text size. `scripts/ui_lint.py <dir>` reports raw numbers.

## Build and try the gallery

```
scripts/dev-build.sh
scripts/dev-run.sh
scripts/dev-run.sh --ctest
scripts/test-on-wayland.sh
```

The normal test run draws offscreen. `test-on-wayland.sh` runs the popup tests again on a
private virtual KWin, where the compositor places popups itself (it needs `kwin_wayland`).

The gallery reads these for screenshots and checks:

| Variable | Meaning |
|---|---|
| `KSTYLE_DEBUG_THEME` | `light` or `dark` |
| `KSTYLE_DEBUG_MOOD` | `refined` or `stage` |
| `KSTYLE_DEBUG_BRAND` | `invoicedesk`, `pdfsumo`, `omnidict`, `resumedesk`, `nightflap` or `paraphrase` |
| `KSTYLE_DEBUG_FONT_PT` | the desktop text size to pretend |
| `KSTYLE_DEBUG_WINDOW_SIZE` | for example `1024x640` |
| `KSTYLE_DEBUG_LIVE_FONT_PT` | change the desktop text size once the window is up |
| `KSTYLE_DEBUG_TEXT_SIZE` | the app's size of text and controls, `1.0` to `1.5` |
| `KSTYLE_DEBUG_LIVE_TEXT_SIZE` | the same, changed once the window is up |
| `KSTYLE_DEBUG_OPEN` | `form`, `confirm`, `sheet`, `settings`, `whatsnew`, `about`, `report`, `moreapps`, `drop`, `droprefuse`, `toast`, `menu`, `list` or `tip` |
| `KSTYLE_DEBUG_GRAB` | write a PNG of the window to this path and quit |
| `KSTYLE_DEBUG_GRAB_FULL` | `1`: grab the whole page, not only what the window shows |
| `KSTYLE_DEBUG_FAULTS` | `1`: print what the checks find; exit 1 if anything |

With `QT_QPA_PLATFORM=offscreen` no display is needed.
