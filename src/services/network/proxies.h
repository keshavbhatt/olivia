#pragma once

#include "core/settings/settings.h"
#include "services/network/proxy_door.h"

#include <QFuture>
#include <QObject>

#include <optional>

namespace olivia::services {

/// The proxy everything Olivia asks of the internet goes through.
class Proxies : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Proxies)

public:
    explicit Proxies(QObject* parent = nullptr);
    ~Proxies() override;

    /// From now on. An address that is none counts as no proxy.
    void use(core::Settings::Proxy proxy, const QString& address);
    /// For the engine and the player, which know only plain HTTP proxies; empty for the straight way.
    [[nodiscard]] QString door() const { return m_door.address(); }

    enum class Answer
    {
        Works,
        /// Nothing answers at the address.
        NotThere,
        /// It wants a name and a password, or others.
        Locked,
        /// It answers, but the internet is not behind it.
        LeadsNowhere,
    };
    /// Whether the music service can be reached through this address.
    [[nodiscard]] QFuture<Answer> test(const QString& address);

Q_SIGNALS:
    void doorChanged();

private:
    void lead(const QNetworkProxy& proxy);

    ProxyDoor m_door;
    int m_asked = 0;
};

/// "socks5://name:password@host:port", "http://host:port" or "host:port"; nothing for any other text.
[[nodiscard]] std::optional<QNetworkProxy> proxyFrom(const QString& address);

} // namespace olivia::services
