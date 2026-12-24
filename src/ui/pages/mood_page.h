#pragma once

#include "core/music/page.h"
#include "services/catalogue/catalogue.h"
#include "ui/music.h"

#include <QWidget>

class QVBoxLayout;

namespace olivia::ui {

/// A mood or a genre: shelves of what goes with it.
class MoodPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MoodPage)

public:
    MoodPage(const Music& music, const core::Card& mood, QWidget* parent = nullptr);
    ~MoodPage() override;

private:
    void load();
    void onAnswer(const services::PageAnswer& answer);
    void showBody(QWidget* body);

    Music m_music;
    core::Card m_mood;
    QVBoxLayout* m_column;
    QWidget* m_body = nullptr;
};

} // namespace olivia::ui
