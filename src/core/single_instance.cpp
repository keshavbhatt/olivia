#include "core/single_instance.h"

#include "core/logging.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>

#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::core {

namespace {

constexpr int kProbeTimeoutMs = 500;
/// A command line longer than this is not a command.
constexpr qint64 kMaxCommandBytes = qint64{64} * 1024;

} // namespace

SingleInstance::SingleInstance(QString key, QObject* parent)
    : QObject(parent)
    , m_key(std::move(key))
    , m_secondary(primaryAnswers(m_key, kProbeTimeoutMs))
{
    if (!m_secondary) {
        listen();
    }
}

SingleInstance::~SingleInstance() = default;

bool SingleInstance::primaryAnswers(const QString& key, int timeoutMs)
{
    QLocalSocket probe;
    probe.connectToServer(key);
    const bool answers = probe.waitForConnected(timeoutMs);
    probe.abort();
    return answers;
}

void SingleInstance::listen()
{
    auto server = std::make_unique<QLocalServer>();
    server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!server->listen(m_key)) {
        // Left behind by a process that ended without closing it: nobody answered the probe.
        QLocalServer::removeServer(m_key);
        if (!server->listen(m_key)) {
            qCWarning(lcCore) << "cannot listen for other starts on" << m_key << server->errorString();
            return;
        }
    }
    connect(server.get(), &QLocalServer::newConnection, this, &SingleInstance::onNewConnection);
    m_server = std::move(server);
}

void SingleInstance::onNewConnection()
{
    while (QLocalSocket* socket = m_server->nextPendingConnection()) {
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] { readCommands(socket); });
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        readCommands(socket);
    }
}

void SingleInstance::readCommands(QLocalSocket* socket)
{
    while (socket->canReadLine()) {
        const QByteArray line = socket->readLine(kMaxCommandBytes).trimmed();
        if (line.isEmpty()) {
            continue;
        }
        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson(line, &error);
        if (error.error != QJsonParseError::NoError || !doc.isObject()) {
            qCWarning(lcCore) << "ignored a command that is not a JSON object:" << error.errorString();
            continue;
        }
        Q_EMIT commandReceived(doc.object());
    }
    if (socket->bytesAvailable() > kMaxCommandBytes) {
        qCWarning(lcCore) << "dropped a connection that sent too much without a line end";
        socket->abort();
    }
}

bool SingleInstance::sendToPrimary(const QJsonObject& command, int timeoutMs) const
{
    if (!m_secondary) {
        return false;
    }
    QLocalSocket socket;
    socket.connectToServer(m_key);
    if (!socket.waitForConnected(timeoutMs)) {
        qCWarning(lcCore) << "the running app does not answer:" << socket.errorString();
        return false;
    }
    const QByteArray line = QJsonDocument(command).toJson(QJsonDocument::Compact) + '\n';
    bool written = socket.write(line) == line.size();
    while (written && socket.bytesToWrite() > 0) {
        written = socket.waitForBytesWritten(timeoutMs);
    }
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState) {
        socket.waitForDisconnected(timeoutMs);
    }
    return written;
}

QString instanceKeyFor(const QString& applicationName)
{
#ifdef Q_OS_UNIX
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (!runtime.isEmpty()) {
        return runtime + u'/' + applicationName + u".instance"_s;
    }
#endif
    QString user = qEnvironmentVariable("USER");
    if (user.isEmpty()) {
        user = qEnvironmentVariable("USERNAME");
    }
    return applicationName + u'-' + user;
}

} // namespace olivia::core
