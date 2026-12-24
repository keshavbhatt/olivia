#pragma once

#include "core/music/song.h"
#include "ui/music.h"

#include <QWidget>

class QLabel;
class QPushButton;

namespace tk::ui {
class Icon;
class ProgressLine;
} // namespace tk::ui

namespace olivia::ui {

/// Says in a row that its song is kept offline, or how much of it is there yet.
class OfflineMark : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(OfflineMark)

public:
    OfflineMark(const Music& music, QString songId, QWidget* parent = nullptr);
    ~OfflineMark() override;

private:
    void refresh();

    Music m_music;
    QString m_songId;
    tk::ui::Icon* m_kept;
    QLabel* m_percent;
};

/// "Keep offline" for all songs of a page, and how far that is.
class KeepOffline : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(KeepOffline)

public:
    /// `what` ends "Keeping ...": "the album".
    KeepOffline(const Music& music, const QString& what, QWidget* page);
    ~KeepOffline() override;

    [[nodiscard]] QPushButton* button() const { return m_button; }
    /// For under the page's head; it shows while songs are on their way.
    [[nodiscard]] QWidget* progress() const;
    /// `name` is what the list of kept songs calls them.
    void setSongs(const QList<core::Song>& songs, const QString& name);

private:
    enum class Shows
    {
        Keep,
        Stop,
        Remove,
    };
    void refresh();
    void act();
    [[nodiscard]] QStringList ids() const;

    Music m_music;
    QPushButton* m_button;
    tk::ui::ProgressLine* m_progress;
    QList<core::Song> m_songs;
    QString m_name;
    Shows m_shows = Shows::Keep;
};

/// Takes songs off this computer and offers them back.
void removeFromOffline(const Music& music, const QList<core::Song>& songs, QWidget* window);
/// The listener's choice to work without the internet, kept for the next start.
void setWorksOffline(const Music& music, bool offline);
/// "412 MB".
[[nodiscard]] QString sizeText(qint64 bytes);

} // namespace olivia::ui
