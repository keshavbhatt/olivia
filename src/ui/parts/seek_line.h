#pragma once

#include "tk/ui/sliders.h"

namespace olivia::ui {

/// Where the song is, as a line to move in it: the part that was heard in the record's colour.
class SeekLine : public tk::ui::LineSlider
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SeekLine)

public:
    explicit SeekLine(const QString& name, QWidget* parent = nullptr);
    ~SeekLine() override;

protected:
    void paintEvent(QPaintEvent* event) override;
};

} // namespace olivia::ui
