#include "services/network/proxy_door.h"

#include <QRandomGenerator>
#include <QTcpSocket>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

constexpr qint64 kLongestHead = 8 * 1024;
/// What may wait on either side; the sender waits then.
constexpr qint64 kMostWaiting = 256 * 1024;
const QByteArray kName = "olivia";

void refuse(QTcpSocket* guest, const QByteArray& answer)
{
    guest->write("HTTP/1.1 " + answer + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    guest->disconnectFromHost();
}

void pass(QTcpSocket* from, QTcpSocket* to)
{
    if (from->isOpen() && to->isWritable() && to->bytesToWrite() < kMostWaiting &&
        from->bytesAvailable() > 0) {
        to->write(from->read(kMostWaiting));
    }
}

void join(QTcpSocket* from, QTcpSocket* to)
{
    from->setReadBufferSize(kMostWaiting);
    QObject::connect(from, &QTcpSocket::readyRead, to, [from, to] { pass(from, to); });
    QObject::connect(to, &QTcpSocket::bytesWritten, from, [from, to] { pass(from, to); });
    QObject::connect(from, &QTcpSocket::disconnected, to, [from, to] {
        if (to->isWritable()) {
            to->write(from->isOpen() ? from->readAll() : QByteArray());
            to->disconnectFromHost();
        }
    });
    pass(from, to);
}

} // namespace

ProxyDoor::ProxyDoor(QObject* parent)
    : QObject(parent)
{
    m_server.setProxy(QNetworkProxy::NoProxy);
    connect(&m_server, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket* guest = m_server.nextPendingConnection()) {
            welcome(guest);
        }
    });
}

ProxyDoor::~ProxyDoor() = default;

bool ProxyDoor::open(const QNetworkProxy& leadsTo)
{
    m_proxy = leadsTo;
    if (m_server.isListening()) {
        return true;
    }
    QByteArray secret(16, '\0');
    for (char& one : secret) {
        one = static_cast<char>(QRandomGenerator::system()->bounded(256));
    }
    m_password = secret.toHex();
    return m_server.listen(QHostAddress::LocalHost);
}

void ProxyDoor::close()
{
    m_server.close();
}

QString ProxyDoor::address() const
{
    if (!m_server.isListening()) {
        return {};
    }
    return u"http://%1:%2@127.0.0.1:%3"_s.arg(QLatin1StringView(kName), QLatin1StringView(m_password))
        .arg(m_server.serverPort());
}

void ProxyDoor::welcome(QTcpSocket* guest)
{
    guest->setReadBufferSize(kMostWaiting);
    connect(guest, &QTcpSocket::disconnected, guest, &QObject::deleteLater);
    connect(guest, &QTcpSocket::readyRead, this, [this, guest] { onAsked(guest); });
}

void ProxyDoor::onAsked(QTcpSocket* guest)
{
    const QByteArray seen = guest->peek(kLongestHead);
    const qsizetype end = seen.indexOf("\r\n\r\n");
    if (end < 0) {
        if (seen.size() >= kLongestHead) {
            refuse(guest, "400 Bad Request");
        }
        return;
    }
    guest->disconnect(this);
    const QList<QByteArray> lines = guest->read(end + 4).split('\n');
    const QByteArray wanted = "basic " + QByteArray(kName + ':' + m_password).toBase64();
    bool knows = false;
    for (const QByteArray& line : lines) {
        const qsizetype colon = line.indexOf(':');
        if (line.left(colon).toLower() == "proxy-authorization") {
            const QByteArray said = line.mid(colon + 1).trimmed();
            knows = said.size() == wanted.size() && said.left(6).toLower() == wanted.left(6) &&
                    said.mid(6) == wanted.mid(6);
        }
    }
    const QList<QByteArray> ask = lines.first().trimmed().split(' ');
    const QUrl target(u"tcp://"_s + QString::fromLatin1(ask.value(1)));
    if (!knows) {
        refuse(guest, "407 Proxy Authentication Required\r\nProxy-Authenticate: Basic realm=\"olivia\"");
    } else if (ask.first() != "CONNECT" || target.host().isEmpty() || target.port() <= 0) {
        refuse(guest, "405 Method Not Allowed");
    } else {
        lead(guest, target.host(), static_cast<quint16>(target.port()));
    }
}

void ProxyDoor::lead(QTcpSocket* guest, const QString& host, quint16 port)
{
    auto* out = new QTcpSocket(guest);
    out->setProxy(m_proxy);
    connect(out, &QTcpSocket::connected, guest, [guest, out] {
        out->disconnect(guest);
        guest->write("HTTP/1.1 200 Connection established\r\n\r\n");
        join(guest, out);
        join(out, guest);
    });
    connect(out, &QTcpSocket::errorOccurred, guest, [guest] { refuse(guest, "502 Bad Gateway"); });
    out->connectToHost(host, port);
}

} // namespace olivia::services
