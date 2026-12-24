#pragma once

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVariantMap>

#include <functional>

namespace olivia::platform {

/// Asks the desktop's Background portal whether the app may start with the computer. It goes when
/// the answer is there.
class AutostartPortal : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(AutostartPortal)

public:
    /// `done` is told whether the app starts with the computer from now on.
    static void ask(bool on, const QStringList& commandLine, QObject* asker, std::function<void(bool)> done);

private Q_SLOTS:
    void onResponse(uint response, const QVariantMap& results);

private:
    AutostartPortal(QObject* asker, std::function<void(bool)> done);
    ~AutostartPortal() override = default;
    void listen(const QString& path);
    void finish(bool on);

    QPointer<QObject> m_asker;
    std::function<void(bool)> m_done;
    QString m_path;
};

} // namespace olivia::platform
