#pragma once

#include <QWidget>

namespace olivia::core {
class Settings;
}

namespace olivia::services {
class Proxies;
}

namespace tk::ui {
class Field;
class StatusLine;
} // namespace tk::ui

class QPushButton;

namespace olivia::ui {

/// Which proxy Olivia goes through, with a field for one set by hand and a way to try it.
class ProxyChoice : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ProxyChoice)

public:
    ProxyChoice(core::Settings& settings, services::Proxies& proxies);
    ~ProxyChoice() override;

private:
    void showKind();
    /// Takes the typed address into use; false when it is none.
    bool take();
    void test();

    core::Settings& m_settings;
    services::Proxies& m_proxies;
    tk::ui::Field* m_kind;
    QWidget* m_byHand;
    tk::ui::Field* m_address;
    QPushButton* m_test;
    tk::ui::StatusLine* m_answer;
    int m_asked = 0;
};

} // namespace olivia::ui
