#pragma once

#include <QWidget>

class QHBoxLayout;

namespace olivia::services {
class Covers;
}

namespace tk::ui {
class ElidedLabel;
}

namespace olivia::ui {

class Cover;

/// The head of a page about one thing: its picture, what it is, its name, and what to do with it.
class Hero : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Hero)

public:
    /// `side` is the picture's, in px at the base text size.
    Hero(services::Covers& covers, int side, QWidget* parent = nullptr);
    ~Hero() override;

    [[nodiscard]] Cover& cover() const { return *m_cover; }
    /// The small line above the name; empty takes it away.
    void setKind(const QString& kind);
    void setTitle(const QString& title);
    void setLine(const QString& line);
    void addAction(QWidget* action);

private:
    Cover* m_cover;
    tk::ui::ElidedLabel* m_kind;
    tk::ui::ElidedLabel* m_title;
    tk::ui::ElidedLabel* m_line;
    QHBoxLayout* m_actions;
};

} // namespace olivia::ui
