#include "services/player/sound_source.h"

namespace olivia::services {

SoundSource::SoundSource(QObject* parent)
    : QObject(parent)
{}

SoundSource::~SoundSource() = default;

} // namespace olivia::services
