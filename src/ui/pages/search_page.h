#pragma once

#include "services/catalogue/catalogue.h"
#include "ui/music.h"

#include <QWidget>

class QVBoxLayout;

namespace tk::ui {
class PageHead;
}

namespace olivia::ui {

/// What was found for the words searched for.
class SearchPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SearchPage)

public:
    explicit SearchPage(const Music& music, QWidget* parent = nullptr);
    ~SearchPage() override;

    void search(const QString& words);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void onAnswer(const QString& words, const services::SongPage& page);
    void showBody(QWidget* body);
    [[nodiscard]] QWidget* waiting() const;
    [[nodiscard]] QWidget* nothing(const QString& words) const;
    [[nodiscard]] QWidget* failed(services::CatalogueError error);
    [[nodiscard]] QWidget* found(const QList<core::Song>& songs);
    [[nodiscard]] QWidget* bestMatch(const core::Song& song);

    Music m_music;
    tk::ui::PageHead* m_head;
    QVBoxLayout* m_column;
    QWidget* m_body = nullptr;
    QString m_words;
    int m_asked = 0;
};

} // namespace olivia::ui
