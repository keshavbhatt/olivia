#pragma once

#include <QString>

#include <optional>

namespace olivia::services {

class Store;

/// How loud each song is, in LUFS, as measured while it was heard.
class SongLoudness
{
public:
    explicit SongLoudness(Store& store);

    [[nodiscard]] std::optional<double> of(const QString& songId) const;
    void keep(const QString& songId, double lufs);

private:
    Store& m_store;
};

} // namespace olivia::services
