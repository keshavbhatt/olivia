#pragma once

#include <QWidget>

namespace olivia::ui {

/// The handle that moves a row of a list: held with the pointer, or a step at a time with the
/// keys Up and Down.
class Grip : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Grip)

public:
    explicit Grip(QWidget* parent = nullptr);
    ~Grip() override;

    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    void held();
    /// -1 is up, 1 is down.
    void stepped(int by);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
};

} // namespace olivia::ui
