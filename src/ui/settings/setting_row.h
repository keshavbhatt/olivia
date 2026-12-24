#pragma once

#include <QWidget>

#include <functional>

class QBoxLayout;
class QLabel;

namespace tk::ui {
class SettingsPage;
class SettingsSection;
class Sheet;
} // namespace tk::ui

namespace olivia::ui {

/// A setting that is neither a switch nor a field: its name, what it does or how it is as a
/// second line, and its control at the right, or under them where there is no room.
class SettingRow : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SettingRow)

public:
    SettingRow(const QString& name, const QString& note, QWidget* control);
    ~SettingRow() override;

    void setNote(const QString& note);

protected:
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;

private:
    void arrange();

    QBoxLayout* m_row;
    QLabel* m_name;
    QLabel* m_note;
    QWidget* m_control;
};

/// The page's one section, without a heading: the page's name says it all.
[[nodiscard]] tk::ui::SettingsSection* onlySection(tk::ui::SettingsPage& page, const QString& name);
/// Asks in place of `sheet` before something is gone for good; the sheet comes back.
void askOver(tk::ui::Sheet* sheet, const QString& question, const QString& detail, const QString& action,
             const std::function<void()>& onYes);

} // namespace olivia::ui
