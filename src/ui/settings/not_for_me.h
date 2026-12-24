#pragma once

#include "ui/music.h"

namespace tk::ui {
class Sheet;
}

namespace olivia::ui {

/// What Olivia never picks, with a way to allow each again, in place of `under`.
void openNotForMe(const Music& music, tk::ui::Sheet* under);

} // namespace olivia::ui
