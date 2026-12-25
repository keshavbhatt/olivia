#pragma once

class QWidget;

namespace olivia::ui {

/// How long a change takes to settle, in ms. With animations turned off nothing moves.
enum Pace : int
{
    /// Another page, or its music arriving.
    Quick = 160,
    /// A cover arriving.
    Calm = 200,
    /// The whole window taking the colours of another record.
    Slow = 480,
};

/// Call it right before a part of what `area` shows changes, or its colours: what it shows now
/// stays over it and fades out. Presses go through to what is under it.
void fadeOver(QWidget* area, Pace pace);

/// Call it right after `area` shows something else altogether: that comes out of the ground of the
/// window. What was there before is gone at once, so the two are never seen through one another.
void fadeIn(QWidget* area, Pace pace);

/// A heart that grows out of `button` and is gone, for a song that was just liked.
void flyHeart(const QWidget* button);

} // namespace olivia::ui
