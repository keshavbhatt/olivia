#pragma once

class QToolButton;

namespace olivia::core {
class Settings;
}

namespace olivia::ui {

/// "More" of the small player: what it shows, its visualizer and how it behaves. The panel to
/// make it see-through has the object name "seeThrough".
void openSmallMenu(core::Settings& settings, QToolButton* button);

/// Whether an app may keep its own window above the others on this desktop.
[[nodiscard]] bool canStayOnTop();

} // namespace olivia::ui
