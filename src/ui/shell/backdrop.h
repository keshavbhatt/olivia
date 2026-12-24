#pragma once

#include <QImage>
#include <QPixmap>
#include <QSize>

class QPainter;

namespace olivia::ui {

/// The cover of what plays, far out of focus behind the whole window.
class Backdrop
{
public:
    void setCover(const QImage& cover);
    /// Fills `size` with the page colour and the cover over it.
    void paint(QPainter& painter, const QSize& size);
    /// The page colours changed.
    void forget() { m_drawn = {}; }

private:
    QImage m_blurred;
    QPixmap m_drawn;
};

} // namespace olivia::ui
