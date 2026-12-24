#pragma once

#include "services/player/visualizer.h"

#include <QHash>
#include <QObject>

namespace olivia::services {

/// The measurements of whichever song is the current one, for whoever draws them.
class VisualizerFeed : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(VisualizerFeed)

public:
    explicit VisualizerFeed(QObject* parent = nullptr);
    ~VisualizerFeed() override;

    /// Follows the song that is measured here from now on.
    void setSource(Visualizer* source);
    /// Which numbers `asker` wants from now on; Off when it wants none. Never touches the sound.
    void want(const QObject* asker, Visualizer::Mode mode);

    /// What is measured now.
    [[nodiscard]] Visualizer::Mode mode() const
    {
        return m_source != nullptr ? m_source->mode() : Visualizer::Mode::Off;
    }

    [[nodiscard]] bool isAvailable() const { return m_source != nullptr && m_source->isAvailable(); }
    [[nodiscard]] bool isRefused() const { return m_source != nullptr && m_source->isRefused(); }

Q_SIGNALS:
    /// As Visualizer::levelsChanged.
    void levelsChanged(const QList<float>& levels, const QList<uint>& colours);

private:
    void tell();

    Visualizer* m_source = nullptr;
    QHash<const QObject*, Visualizer::Mode> m_wanted;
};

} // namespace olivia::services
