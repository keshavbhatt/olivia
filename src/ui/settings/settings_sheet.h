#pragma once

#include "ui/music.h"

class QWidget;

namespace tk::ui {
class SettingsPage;
class SettingsSheet;
} // namespace tk::ui

namespace olivia::ui {

/// The pages of Settings, in their order.
enum class SettingsPlace
{
    Playback,
    Recommendations,
    Library,
    Desktop,
    Appearance,
    Internet,
};

tk::ui::SettingsSheet* openSettings(const Music& music, QWidget* window,
                                    SettingsPlace place = SettingsPlace::Playback);

/// What openSettings() fills each page with.
namespace settings_pages {

void fillPlayback(const Music& music, tk::ui::SettingsPage& page);
void fillRecommendations(const Music& music, tk::ui::SettingsSheet* sheet, tk::ui::SettingsPage& page);
void fillLibrary(const Music& music, tk::ui::SettingsSheet* sheet, tk::ui::SettingsPage& page);
void fillDesktop(const Music& music, tk::ui::SettingsPage& page);
void fillAppearance(const Music& music, tk::ui::SettingsPage& page);
void fillInternet(const Music& music, tk::ui::SettingsPage& page);

} // namespace settings_pages

} // namespace olivia::ui
