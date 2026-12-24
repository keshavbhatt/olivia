#pragma once

#include "services/engine/engine.h"
#include "services/licensing/supporter.h"
#include "services/network/proxies.h"
#include "services/offline/heard_songs.h"

#include <QNetworkAccessManager>
#include <QTemporaryDir>

/// The parts of ui::Music a test of the window has no use for of its own.
struct OtherParts
{
    QTemporaryDir dir;
    QNetworkAccessManager network;
    olivia::services::Engine engine{network, dir.filePath(QStringLiteral("engine")),
                                    QUrl(QStringLiteral("http://127.0.0.1:1/"))};
    olivia::services::HeardSongs heard{dir.filePath(QStringLiteral("heard"))};
    olivia::services::Proxies proxies;
    olivia::services::Supporter supporter;
};
