#pragma once

#include "services/player/sound_source.h"

namespace olivia::services {

class HeardSongs;
class OfflineSongs;
class OwnFiles;

/// Songs that are on this computer, as files or kept offline, are heard from there, all others
/// from where `others` finds them.
class OwnSounds : public SoundSource
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(OwnSounds)

public:
    OwnSounds(const OwnFiles& files, const OfflineSongs& offline, SoundSource& others,
              QObject* parent = nullptr);
    ~OwnSounds() override;

    void find(const QString& songId) override;
    void stopFinding() override;
    void forget(const QString& songId) override;
    [[nodiscard]] std::optional<Sound> known(const QString& songId) const override;

    /// Songs heard before are heard from there again.
    void setHeard(const HeardSongs* heard) { m_heard = heard; }
    /// While it is off, only what is on this computer is heard.
    void setOthersOff(bool off) { m_othersOff = off; }

private:
    [[nodiscard]] std::optional<Sound> here(const QString& songId) const;

    const OwnFiles& m_files;
    const OfflineSongs& m_offline;
    const HeardSongs* m_heard = nullptr;
    bool m_othersOff = false;
    SoundSource& m_others;
};

} // namespace olivia::services
