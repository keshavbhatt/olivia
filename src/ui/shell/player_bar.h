#pragma once

#include <QWidget>

namespace olivia::ui {

/// The bar under the window: what plays and its controls. With nothing playing it says how to
/// begin.
class PlayerBar : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlayerBar)

public:
    explicit PlayerBar(QWidget* parent = nullptr);
    ~PlayerBar() override;

    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
};

} // namespace olivia::ui
