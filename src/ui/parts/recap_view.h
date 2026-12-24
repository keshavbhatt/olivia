#pragma once

#include "core/music/recap.h"
#include "ui/music.h"

#include <QWidget>

class QBoxLayout;

namespace olivia::ui {

/// What a month or a year sounded like.
class RecapView : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RecapView)

public:
    enum class For
    {
        Page,
        /// Without anything to press, under its own title.
        Picture,
    };
    /// `name` is what the picture is titled with: "December 2026".
    RecapView(const Music& music, const core::Recap& recap, core::Span span, const QString& name, For use,
              QWidget* parent = nullptr);
    ~RecapView() override;

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    [[nodiscard]] QWidget* makeListened(const core::Recap& recap);
    [[nodiscard]] QWidget* makeFirst(const core::Recap::TopSong& first);
    [[nodiscard]] QWidget* makeSongs(const QList<core::Recap::TopSong>& songs);
    [[nodiscard]] QWidget* makeArtists(const QList<core::Recap::TopArtist>& artists);

    Music m_music;
    core::Span m_span;
    For m_use;
    QBoxLayout* m_cards;
};

/// "19 hours", or "38 minutes" under one.
[[nodiscard]] QString hoursText(std::chrono::milliseconds time);

} // namespace olivia::ui
