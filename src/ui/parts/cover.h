#pragma once

#include <QImage>
#include <QPixmap>
#include <QUrl>
#include <QWidget>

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
    /// Four pictures as one; the first alone when there are fewer.
    void setCovers(const QList<QUrl>& covers);
    /// The glyph that stands in for a picture that is not there.
    void setStandIn(const QString& glyph);
    /// A circle, for people.
    void setRound(bool round);
    /// This many real px, instead of the side it was made with.
    void setSide(int px);
    [[nodiscard]] const QImage& image() const { return m_image; }

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

Q_SIGNALS:
    /// The picture is there, or gone.
    void imageChanged();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    services::Covers& m_covers;
    int m_side;
    int m_fixed = 0;
    bool m_round = false;
    QString m_standIn = QStringLiteral("music");
    QUrl m_cover;
    QList<QUrl> m_quarters;
    QImage m_image;
    QPixmap m_drawn;
};

} // namespace olivia::ui
