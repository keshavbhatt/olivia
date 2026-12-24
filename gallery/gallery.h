// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/style.h"

#include <QList>
#include <QString>
#include <QWidget>

class QComboBox;
class QScrollArea;
class QVBoxLayout;

namespace gallery {

struct BrandChoice
{
    QString key;
    QString name;
    tk::ui::Brand brand;
};
[[nodiscard]] const QList<BrandChoice>& brands();

/// The window: a bar to switch theme, mood, app colour and text size, and under it every part.
class Gallery : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Gallery)

public:
    explicit Gallery(QWidget* parent = nullptr);
    ~Gallery() override;

    /// Makes the window as tall as its content, so one grab holds everything.
    void growToContent();
    /// Saves the window to `path`; with `sections`, also each section to "<path>-<id>.png".
    bool grab(const QString& path, bool sections);
    [[nodiscard]] QWidget* content() const { return m_content; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void rebuild();
    QWidget* buildBar();

    QVBoxLayout* m_column;
    QWidget* m_bar = nullptr;
    QScrollArea* m_scroll;
    QWidget* m_content = nullptr;
    QList<std::pair<QString, QWidget*>> m_sections;
    bool m_rebuilding = false;
};

} // namespace gallery
