#pragma once

#include <QAbstractButton>
#include <QImage>
#include <QPixmap>
#include <QUrl>

namespace olivia::services {
class Covers;
}

namespace olivia::ui {

/// A square to choose a picture with; it shows the one chosen.
class PictureButton : public QAbstractButton
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PictureButton)

public:
    explicit PictureButton(services::Covers& covers, QWidget* parent = nullptr);
    ~PictureButton() override;

    void setPicture(const QUrl& picture);
    void setPicture(const QImage& picture);

    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    services::Covers& m_covers;
    QImage m_picture;
};

} // namespace olivia::ui
