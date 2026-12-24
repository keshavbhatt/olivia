#pragma once

class QKeyEvent;

namespace olivia::ui {

struct Music;

/// The keys that drive what plays, alone and in every window: Space, S, R, M and the arrows.
/// Whether this was one of them.
bool pressPlayerKey(const Music& music, const QKeyEvent& event);

} // namespace olivia::ui
