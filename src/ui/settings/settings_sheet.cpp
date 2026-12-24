#include "ui/settings/settings_sheet.h"

#include "tk/ui/shared.h"

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kWidth = 760;
constexpr int kPagesHeight = 410;

} // namespace

tk::ui::SettingsSheet* openSettings(const Music& music, QWidget* window, SettingsPlace place)
{
    using tk::ui::SettingsSheet;
    auto* sheet = new SettingsSheet;
    sheet->setObjectName(u"settingsSheet"_s);
    sheet->setWidthPx(kWidth);
    sheet->setPagesHeightPx(kPagesHeight);
    // In the order of SettingsPlace.
    settings_pages::fillPlayback(music, *sheet->addPage(u"play"_s, SettingsSheet::tr("Playback")));
    settings_pages::fillRecommendations(music, sheet,
                                        *sheet->addPage(u"sparkles"_s, SettingsSheet::tr("Recommendations")));
    settings_pages::fillLibrary(music, sheet, *sheet->addPage(u"library"_s, SettingsSheet::tr("Library")));
    settings_pages::fillDesktop(music, *sheet->addPage(u"app-window"_s, SettingsSheet::tr("Desktop")));
    settings_pages::fillAppearance(music, *sheet->addPage(u"image"_s, SettingsSheet::tr("Appearance")));
    settings_pages::fillInternet(music, *sheet->addPage(u"globe"_s, SettingsSheet::tr("Internet")));
    sheet->setCurrentPage(static_cast<int>(place));
    sheet->open(window);
    return sheet;
}

} // namespace olivia::ui
