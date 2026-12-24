#pragma once

#include <QByteArray>
#include <QNetworkProxy>
#include <QTcpServer>

class QTcpSocket;

namespace olivia::services {

/// A way through a proxy of any kind for programs and libraries that know only plain HTTP ones:
/// a door on this computer that takes their connections and leads them through the real proxy.
/// It opens only to those who know its password.
class ProxyDoor : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ProxyDoor)

public:
    explicit ProxyDoor(QObject* parent = nullptr);
    ~ProxyDoor() override;

    /// False when this computer refuses the door.
    bool open(const QNetworkProxy& leadsTo);
    void close();
    /// "http://name:password@127.0.0.1:port", or empty while it is closed.
    [[nodiscard]] QString address() const;

private:
    void welcome(QTcpSocket* guest);
    void onAsked(QTcpSocket* guest);
    void lead(QTcpSocket* guest, const QString& host, quint16 port);

    QTcpServer m_server;
    QNetworkProxy m_proxy;
    QByteArray m_password;
};

} // namespace olivia::services
