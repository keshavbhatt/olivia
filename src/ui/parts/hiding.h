#pragma once

#include "services/home/hidden_suggestions.h"
#include "ui/music.h"

class QMenu;
class QWidget;

namespace olivia::ui {

/// Fills the menu of a suggestion on Home: hide it, never hear of its artist, hide its shelf.
/// Each can be undone from the message that follows.
void fillHideMenu(QMenu* menu, const Music& music, services::HiddenSuggestions::Shelf shelf,
                  const QString& shelfTitle, const core::Card& card, QWidget* home);

} // namespace olivia::ui
