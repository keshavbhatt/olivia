#pragma once

#include "services/player/sound_source.h"

namespace olivia::services {

class OwnFiles;

/// Songs that are files are heard from there, all others from where `others` finds them.
class OwnSounds : public SoundSource
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(OwnSounds)

public:
    OwnSounds(const OwnFiles& files, SoundSource& others, QObject* parent = nullptr);
    ~OwnSounds() override;

    void find(const QString& songId) override;
    void stopFinding() override;
    void forget(const QString& songId) override;
    [[nodiscard]] std::optional<Sound> known(const QString& songId) const override;

private:
    const OwnFiles& m_files;
    SoundSource& m_others;
};

} // namespace olivia::services
