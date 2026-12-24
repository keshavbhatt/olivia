#pragma once

#include "core/music/page.h"
#include "services/catalogue/catalogue.h"
#include "ui/music.h"

#include <QElapsedTimer>
#include <QWidget>

#include <optional>

class QComboBox;
class QPushButton;
class QVBoxLayout;

namespace tk::ui {
class Tabs;
}

namespace olivia::ui {

/// What there is to find without words: the top songs of a country, new music, moods and genres.
class BrowsePage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(BrowsePage)

public:
    enum Tab
    {
        TopSongs,
        NewMusic,
        Moods,
        Radio,
    };

    explicit BrowsePage(const Music& music, QWidget* parent = nullptr);
    ~BrowsePage() override;

    void showTab(Tab tab);

protected:
    void showEvent(QShowEvent* event) override;

private:
    [[nodiscard]] QWidget* makeHead();
    /// Shows the open tab: what is known of it, or a wait while it is asked for.
    void showOpenTab();
    void askForChart();
    void askForNew();
    void askForMoods();
    void askForFirstMood();
    void onChart(const services::ChartAnswer& answer);
    void fillCountries();
    [[nodiscard]] QWidget* makeChart();
    [[nodiscard]] QWidget* makeNew();
    [[nodiscard]] QWidget* makeMoods();
    [[nodiscard]] QWidget* makeRadio();
    void showBody(QWidget* body);

    Music m_music;
    tk::ui::Tabs* m_tabs;
    QPushButton* m_play;
    QComboBox* m_country;
    QVBoxLayout* m_column;
    QWidget* m_body = nullptr;
    /// Of the first mood, on the tab of moods.
    core::Shelf m_firstMood;
    std::optional<services::ChartAnswer> m_chart;
    std::optional<services::PageAnswer> m_new;
    std::optional<services::PageAnswer> m_moods;
    int m_askedChart = 0;
    QElapsedTimer m_age;
};

} // namespace olivia::ui
