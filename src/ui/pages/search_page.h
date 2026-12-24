#pragma once

#include "services/catalogue/catalogue.h"
#include "ui/music.h"

#include <QWidget>

class QVBoxLayout;

namespace tk::ui {
class PageHead;
class SegmentBox;
} // namespace tk::ui

namespace olivia::ui {

class CardGrid;
class SongList;

/// What was found for the words searched for: the best of everything, or all of one kind.
class SearchPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SearchPage)

public:
    enum Tab
    {
        All,
        Songs,
        Albums,
        Artists,
        Playlists,
        Files,
    };

    explicit SearchPage(const Music& music, QWidget* parent = nullptr);
    ~SearchPage() override;

    void search(const QString& words);
    [[nodiscard]] const QString& words() const { return m_words; }

Q_SIGNALS:
    /// To search for these words instead.
    void otherAsked(const QString& words);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void find();
    void findAll(int asked);
    void onAll(const services::SongPage& songs, const services::PageAnswer& mixed);
    void onKind(const services::PageAnswer& answer);
    void showFiles();
    void loadMore();
    void showBody(QWidget* body);
    [[nodiscard]] QWidget* waiting() const;
    /// Songs among the listener's own files, beside what was found online.
    void addFiles(QVBoxLayout* column);
    [[nodiscard]] QWidget* nothing();
    [[nodiscard]] QWidget* failed(services::CatalogueError error);
    /// The listener's own files with those words, when nothing else can be searched.
    [[nodiscard]] QWidget* onlyHere(const QList<core::Song>& songs);
    [[nodiscard]] QWidget* bestMatch(const core::Card& card);
    [[nodiscard]] SongList* songList(const QList<core::Song>& songs);

    Music m_music;
    tk::ui::PageHead* m_head;
    tk::ui::SegmentBox* m_tabs;
    QVBoxLayout* m_column;
    QWidget* m_body = nullptr;
    /// Of the kind that shows; one of them.
    SongList* m_songs = nullptr;
    CardGrid* m_grid = nullptr;
    QList<core::Card> m_cards;
    QWidget* m_more = nullptr;
    QString m_next;
    QString m_words;
    int m_asked = 0;
};

} // namespace olivia::ui
