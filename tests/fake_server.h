#pragma once

#include <QByteArray>
#include <QHash>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

struct FakeAnswer
{
    int status = 200;
    QByteArray body{};
    /// Where a redirect leads, from this server's root.
    QByteArray location{};
    /// The length the head promises, for a connection that breaks off; 0 promises the truth.
    qsizetype promises = 0;
};

/// A web server on this computer that answers what a test tells it to, and keeps what it was
/// asked.
class FakeServer : public QTcpServer
{
public:
    /// `otherwise` answers every path that has no answer of its own.
    explicit FakeServer(FakeAnswer otherwise = {.status = 404})
        : m_otherwise(std::move(otherwise))
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* socket = nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }

    void answer(const QString& path, const FakeAnswer& answer) { m_answers.insert(path, answer); }
    [[nodiscard]] QUrl address(const QString& path) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(serverPort()) + path);
    }
    [[nodiscard]] QStringList asked() const { return m_asked; }
    [[nodiscard]] QByteArray lastHead() const { return m_head; }
    [[nodiscard]] QByteArray lastBody() const { return m_body; }

private:
    void read(QTcpSocket* socket)
    {
        QByteArray& in = m_reading[socket];
        in += socket->readAll();
        const qsizetype end = in.indexOf("\r\n\r\n");
        if (end < 0) {
            return;
        }
        const QByteArray head = in.left(end);
        qsizetype length = 0;
        qsizetype from = 0;
        qsizetype to = -1;
        const QList<QByteArray> lines = head.split('\n');
        for (const QByteArray& line : lines) {
            if (line.toLower().startsWith("content-length:")) {
                length = line.mid(line.indexOf(':') + 1).trimmed().toLongLong();
            } else if (line.toLower().startsWith("range: bytes=")) {
                const QList<QByteArray> range = line.mid(line.indexOf('=') + 1).trimmed().split('-');
                from = range.first().toLongLong();
                to = range.value(1).isEmpty() ? -1 : range.value(1).toLongLong();
            }
        }
        if (in.size() < end + 4 + length) {
            return;
        }
        m_head = head;
        m_body = in.mid(end + 4, length);
        m_reading.remove(socket);
        const QString path = QUrl(QString::fromUtf8(head.split(' ').value(1))).path();
        m_asked.append(path);
        const FakeAnswer answer = m_answers.value(path, m_otherwise);
        const qsizetype size = qMax(answer.body.size(), answer.promises);
        const bool part = (from > 0 || to >= 0) && from < size && answer.status == 200;
        QByteArray out =
            "HTTP/1.1 " + QByteArray::number(part ? 206 : answer.status) + " X\r\nConnection: close\r\n";
        if (!answer.location.isEmpty()) {
            out += "Location: " + address(QString::fromUtf8(answer.location)).toEncoded() + "\r\n";
        }
        if (answer.status == 200) {
            out += "Accept-Ranges: bytes\r\n";
        }
        const qsizetype until = part && to >= 0 ? qMin(size, to + 1) : size;
        if (part) {
            out += "Content-Range: bytes " + QByteArray::number(from) + '-' + QByteArray::number(until - 1) +
                   '/' + QByteArray::number(size) + "\r\n";
        } else {
            from = 0;
        }
        socket->write(out + "Content-Length: " + QByteArray::number(until - from) + "\r\n\r\n" +
                      answer.body.mid(from, until - from));
        socket->disconnectFromHost();
    }

    FakeAnswer m_otherwise;
    QHash<QString, FakeAnswer> m_answers;
    QHash<QTcpSocket*, QByteArray> m_reading;
    QStringList m_asked;
    QByteArray m_head;
    QByteArray m_body;
};
