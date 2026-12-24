#include "services/player/visualizer_feed.h"

namespace olivia::services {

VisualizerFeed::VisualizerFeed(QObject* parent)
    : QObject(parent)
{}

VisualizerFeed::~VisualizerFeed() = default;

void VisualizerFeed::setSource(Visualizer* source)
{
    if (source == m_source) {
        return;
    }
    if (m_source != nullptr) {
        disconnect(m_source, nullptr, this, nullptr);
        m_source->setMode(Visualizer::Mode::Off);
    }
    m_source = source;
    if (m_source != nullptr) {
        connect(m_source, &Visualizer::levelsChanged, this, &VisualizerFeed::levelsChanged);
    }
    tell();
}

void VisualizerFeed::want(const QObject* asker, Visualizer::Mode mode)
{
    if (mode == Visualizer::Mode::Off) {
        m_wanted.remove(asker);
    } else {
        m_wanted.insert(asker, mode);
    }
    tell();
}

void VisualizerFeed::tell()
{
    if (m_source != nullptr) {
        const QList<Visualizer::Mode> wanted = m_wanted.values();
        m_source->setMode(wanted.isEmpty() ? Visualizer::Mode::Off : wanted.constFirst());
    }
}

} // namespace olivia::services
