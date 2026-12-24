#pragma once

#include <QAbstractSlider>

namespace olivia::ui {

/// One band of the equalizer: an upright line with a knob, filled from its foot. Its steps are
/// half decibels.
class BandSlider : public QAbstractSlider
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(BandSlider)

public:
    explicit BandSlider(const QString& name, QWidget* parent = nullptr);
    ~BandSlider() override;

    static constexpr int kStepsPerDb = 2;
    /// Drawn faint while the equalizer is off.
    void setQuiet(bool quiet);

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void sliderChange(SliderChange change) override;

private:
    [[nodiscard]] double knob() const;
    [[nodiscard]] int valueAt(double y) const;
    void tell();

    QString m_name;
    bool m_quiet = false;
};

} // namespace olivia::ui
