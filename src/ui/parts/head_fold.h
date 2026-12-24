#pragma once

#include <QList>
#include <QObject>

class QPushButton;

namespace tk::ui {
class PageHead;
}

namespace olivia::ui {

/// Shows the buttons of a page's head by their icons alone, the last first, while the title would
/// be cut beside their words. The words are then in their tooltips.
class HeadFold : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(HeadFold)

public:
    explicit HeadFold(tk::ui::PageHead* head);
    ~HeadFold() override;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void fit();
    [[nodiscard]] QList<QPushButton*> buttons() const;

    tk::ui::PageHead* m_head;
    int m_fontHeight = 0;
    bool m_fitting = false;
};

} // namespace olivia::ui
