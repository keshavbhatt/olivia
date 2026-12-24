#pragma once

#include <QWidget>

namespace olivia::ui {

/// Lies over all of a small window without a frame: rounds its corners, draws its edge and lets
/// the desktop show through. The window has to be translucent.
class Veil : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Veil)

public:
    explicit Veil(QWidget* window);
    ~Veil() override;

    /// How much shows through, in percent.
    void setClear(int percent);
    [[nodiscard]] int clear() const { return m_clear; }

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    int m_clear = 0;
};

} // namespace olivia::ui
