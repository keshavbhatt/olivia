#pragma once

#include "services/player/sound_source.h"

#include <QByteArray>
#include <QDataStream>
#include <QHash>
#include <QIODevice>
#include <QStringList>

/// A tone nobody hears, as a WAV file.
inline QByteArray tone(double seconds)
{
    constexpr quint32 kRate = 8000;
    const quint32 length = static_cast<quint32>(seconds * kRate) * 2;
    QByteArray wav;
    QDataStream out(&wav, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << length + 36;
    out.writeRawData("WAVEfmt ", 8);
    out << quint32(16) << quint16(1) << quint16(1) << kRate << kRate * 2 << quint16(2) << quint16(16);
    out.writeRawData("data", 4);
    out << length;
    wav.append(QByteArray(static_cast<qsizetype>(length), '\1'));
    return wav;
}

/// Knows the songs a test names, and keeps what it was asked.
class FakeSounds : public olivia::services::SoundSource
{
public:
    void find(const QString& songId) override
    {
        looked.append(songId);
        if (failing.contains(songId)) {
            Q_EMIT failed(songId, olivia::services::SoundError::Unavailable);
        } else if (sounds.contains(songId)) {
            Q_EMIT found(sounds.value(songId));
        }
    }
    void stopFinding() override {}
    void forget(const QString& songId) override { forgotten.append(songId); }
    [[nodiscard]] std::optional<olivia::services::Sound> known(const QString& songId) const override
    {
        return ahead.contains(songId) ? std::optional(sounds.value(songId)) : std::nullopt;
    }
    void prepare(const QString& songId)
    {
        ahead.append(songId);
        Q_EMIT prepared(songId);
    }

    QHash<QString, olivia::services::Sound> sounds;
    QStringList ahead;
    QStringList failing;
    QStringList looked;
    QStringList forgotten;
};
