#pragma once

#include <QObject>
#include <QString>

namespace olivia::services {

/// Songs that were heard whole, kept as they arrived so that they start at once the next time.
/// The ones not heard for longest leave when the room is used up.
class HeardSongs : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(HeardSongs)

public:
    /// `folder` is its own: other files in it are taken away.
    explicit HeardSongs(QString folder, QObject* parent = nullptr);
    ~HeardSongs() override;

    /// The room they may take; 0 keeps none.
    void setMost(qint64 bytes);
    /// Songs are kept apart by their quality, one letter or more.
    void setQuality(const QString& quality) { m_quality = quality; }

    /// The song's file; empty when there is none. It counts as heard now.
    [[nodiscard]] QString use(const QString& songId) const;
    [[nodiscard]] bool has(const QString& songId) const;
    /// Where a song that is heard now is to be written; empty when it is not wanted.
    [[nodiscard]] QString placeFor(const QString& songId) const;
    /// The file at that place is whole, or is not and goes.
    void take(const QString& place, bool whole);

    [[nodiscard]] qint64 bytes() const { return m_bytes; }
    /// The song's file cannot be played.
    void discard(const QString& songId);
    void empty();

Q_SIGNALS:
    void changed();

private:
    [[nodiscard]] QString fileOf(const QString& songId) const;
    /// Counts what is there, and takes away what is too much.
    void tidy();

    QString m_folder;
    QString m_quality;
    qint64 m_most = 0;
    qint64 m_bytes = 0;
};

} // namespace olivia::services
