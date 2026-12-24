#pragma once

#include "core/music/song.h"

#include <QImage>
#include <QPixmap>
#include <QUrl>
#include <QVariantAnimation>
#include <QWidget>

#include <memory>

class QPainter;

namespace olivia::services {
class Covers;
}

namespace olivia::ui {

/// The cover of a song in a square with round corners; a note stands in for one that is not
/// there.
class Cover : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Cover)

public:
    /// `side` px at the base text size.
    Cover(services::Covers& covers, int side, QWidget* parent = nullptr);
    ~Cover() override;

    void setCover(const QUrl& cover);
    /// Its cover, or a sign for a station.
    void setSong(const core::Song& song);
    /// Four pictures as one; the first alone when there are fewer.
    void setCovers(const QList<QUrl>& covers);
    /// The glyph that stands in for a picture that is not there.
    void setStandIn(const QString& glyph);
    /// A circle, for people.
    void setRound(bool round);
    /// This many real px, instead of the side it was made with.
    void setSide(int px);
    /// A press on it does something: `tip` says what.
    void setClickable(const QString& tip);
    [[nodiscard]] const QImage& image() const { return m_image; }

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

Q_SIGNALS:
    /// The picture is there, or gone.
    void imageChanged();
    void clicked();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    /// What it draws now goes over into what it draws next.
    void fade();
    void draw(QPainter& painter);
    void take(const QImage& image);

    services::Covers& m_covers;
    int m_side;
    int m_fixed = 0;
    bool m_round = false;
    bool m_clickable = false;
    QString m_standIn = QStringLiteral("music");
    QUrl m_cover;
    QList<QUrl> m_quarters;
    QImage m_image;
    QPixmap m_drawn;
    QPixmap m_before;
    std::unique_ptr<QVariantAnimation> m_coming;
};

} // namespace olivia::ui
