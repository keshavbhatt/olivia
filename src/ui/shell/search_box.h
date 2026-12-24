#pragma once

#include "core/music/song.h"
#include "ui/music.h"

#include <QStringList>
#include <QTimer>
#include <QWidget>

class QLineEdit;

namespace olivia::ui {

class SuggestionList;

/// The search field, with past searches and suggestions under it while it is typed in.
class SearchBox : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SearchBox)

public:
    explicit SearchBox(const Music& music, QWidget* parent = nullptr);
    ~SearchBox() override;

    [[nodiscard]] QLineEdit* field() const { return m_field; }
    /// Shows what is searched for, without suggesting anything.
    void setWords(const QString& words);
    /// The list under the field, for tests.
    [[nodiscard]] SuggestionList* suggestions() const { return m_list; }

    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    void searched(const QString& words);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool onKey(int key);
    void search(const QString& words);
    void ask();
    /// Liked songs, songs kept offline and files with these words, a few of them.
    [[nodiscard]] QList<core::Song> ownWith(const QString& words) const;
    void showList();
    void hideList();

    Music m_music;
    QLineEdit* m_field;
    /// Moves into the window when it is first shown, to float over the page.
    SuggestionList* m_list;
    QTimer m_typing;
    QString m_askedFor;
    QStringList m_suggested;
    QList<core::Song> m_own;
};

} // namespace olivia::ui
