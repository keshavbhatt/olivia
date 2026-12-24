#pragma once

class QWidget;

namespace olivia::ui {

/// How long a change takes to settle, in ms. With animations turned off nothing moves.
enum Pace : int
{
    /// Another page, or its music arriving.
    Quick = 140,
    /// A cover arriving.
    Calm = 200,
    /// The whole window taking the colours of another record.
    Slow = 480,
};

/// Call it right before `area` changes: what it shows now stays over it and fades out. Presses go
/// through to what is under it.
void fadeOver(QWidget* area, Pace pace);

/// A heart that grows out of `button` and is gone, for a song that was just liked.
void flyHeart(const QWidget* button);

} // namespace olivia::ui
