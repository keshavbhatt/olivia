#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>

#include <memory>

class QLocalServer;
class QLocalSocket;

namespace olivia::core {

/// One running app per profile, and the channel later starts use to talk to it.
///
/// The first process to listen on the key is the primary. A later process finds it there,
/// becomes a secondary, sends its commands and exits. A command is one JSON object, written as
/// one line of compact JSON: {"command": "activate"}, and later ones such as
/// {"command": "play", "url": "..."}.
class SingleInstance : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SingleInstance)

public:
    explicit SingleInstance(QString key, QObject* parent = nullptr);
    ~SingleInstance() override;

    /// Listening for later starts.
    [[nodiscard]] bool isPrimary() const { return m_server != nullptr; }
    /// Another process answered on the key. Neither this nor isPrimary() when listening failed:
    /// the app then runs on its own.
    [[nodiscard]] bool isSecondary() const { return m_secondary; }
    [[nodiscard]] QString key() const { return m_key; }

    /// Secondary only. Sends one command; false when it could not be delivered in time.
    [[nodiscard]] bool sendToPrimary(const QJsonObject& command, int timeoutMs = 2000) const;

Q_SIGNALS:
    /// Primary only. Every command a secondary sent.
    void commandReceived(const QJsonObject& command);

private:
    [[nodiscard]] static bool primaryAnswers(const QString& key, int timeoutMs);
    void listen();
    void onNewConnection();
    void readCommands(QLocalSocket* socket);

    QString m_key;
    bool m_secondary = false;
    std::unique_ptr<QLocalServer> m_server;
};

/// The key for an application name (which carries the profile): a socket in the user's own
/// runtime folder where there is one, otherwise a name with the user's name in it.
[[nodiscard]] QString instanceKeyFor(const QString& applicationName);

} // namespace olivia::core
