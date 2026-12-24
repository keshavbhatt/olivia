#include "platform/autostart_portal.h"

#include "platform/logging.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

using namespace Qt::StringLiterals;

namespace olivia::platform {

namespace {

const QString kService = u"org.freedesktop.portal.Desktop"_s;
const QString kPath = u"/org/freedesktop/portal/desktop"_s;
const QString kRequest = u"org.freedesktop.portal.Request"_s;

} // namespace

AutostartPortal::AutostartPortal(QObject* asker, std::function<void(bool)> done)
    : QObject(QCoreApplication::instance())
    , m_asker(asker)
    , m_done(std::move(done))
{}

void AutostartPortal::ask(bool on, const QStringList& commandLine, QObject* asker,
                          std::function<void(bool)> done)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    auto* request = new AutostartPortal(asker, std::move(done));
    static int asked = 0;
    const QString token = u"olivia_autostart_%1"_s.arg(++asked);
    // The answer comes on a path made of this connection's name and the token: listening before
    // asking cannot miss one that comes at once.
    const QString sender = bus.baseService().mid(1).replace(u'.', u'_');
    request->listen(kPath + u"/request/"_s + sender + u'/' + token);

    QDBusMessage call = QDBusMessage::createMethodCall(
        kService, kPath, u"org.freedesktop.portal.Background"_s, u"RequestBackground"_s);
    call << QString()
         << QVariantMap{{u"handle_token"_s, token},
                        {u"reason"_s, tr("Olivia starts with the computer.")},
                        {u"autostart"_s, on},
                        {u"commandline"_s, commandLine},
                        {u"dbus-activatable"_s, false}};
    auto* waiting = new QDBusPendingCallWatcher(bus.asyncCall(call), request);
    connect(waiting, &QDBusPendingCallWatcher::finished, request, [request, waiting] {
        waiting->deleteLater();
        const QDBusPendingReply<QDBusObjectPath> reply = *waiting;
        if (reply.isError()) {
            qCWarning(lcPlatform) << "the desktop does not answer:" << reply.error().message();
            request->finish(false);
        } else if (reply.value().path() != request->m_path) {
            // An older portal names a path of its own.
            request->listen(reply.value().path());
        }
    });
}

void AutostartPortal::listen(const QString& path)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!m_path.isEmpty()) {
        bus.disconnect(kService, m_path, kRequest, u"Response"_s, this, SLOT(onResponse(uint, QVariantMap)));
    }
    m_path = path;
    bus.connect(kService, m_path, kRequest, u"Response"_s, this, SLOT(onResponse(uint, QVariantMap)));
}

void AutostartPortal::onResponse(uint response, const QVariantMap& results)
{
    finish(response == 0 && results.value(u"autostart"_s).toBool());
}

void AutostartPortal::finish(bool on)
{
    if (m_done && m_asker != nullptr) {
        std::exchange(m_done, nullptr)(on);
    }
    deleteLater();
}

} // namespace olivia::platform
