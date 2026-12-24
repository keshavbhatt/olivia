#include "platform/notifier.h"

#include "platform/logging.h"

#ifdef OLIVIA_HAVE_DBUS
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#endif
#include <QFile>
#include <QGuiApplication>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace olivia::platform {

#ifdef OLIVIA_HAVE_DBUS

namespace {

const QString kName = u"org.freedesktop.Notifications"_s;
const QString kPath = u"/org/freedesktop/Notifications"_s;
const QString kPortal = u"org.freedesktop.portal.Desktop"_s;
const QString kPortalPath = u"/org/freedesktop/portal/desktop"_s;
const QString kPortalInterface = u"org.freedesktop.portal.Notification"_s;
/// The portal's name for the one message.
const QString kSong = u"song"_s;

bool isInFlatpak()
{
    return qEnvironmentVariableIsSet("FLATPAK_ID");
}

} // namespace

Notifier::Notifier(QObject* parent)
    : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (isInFlatpak()) {
        bus.connect(kPortal, kPortalPath, kPortalInterface, u"ActionInvoked"_s, this,
                    SLOT(onPortalAction(QString, QString, QVariantList)));
        return;
    }
    bus.connect(kName, kPath, kName, u"ActionInvoked"_s, this, SLOT(onAction(uint, QString)));
    bus.connect(kName, kPath, kName, u"NotificationClosed"_s, this, SLOT(onClosed(uint, uint)));
}

Notifier::~Notifier() = default;

void Notifier::show(const Message& message)
{
    if (isInFlatpak()) {
        showByPortal(message);
        return;
    }
    QStringList actions{u"default"_s, QString()};
    for (const auto& [name, words] : message.buttons) {
        actions << name << words;
    }
    QVariantMap hints{{u"desktop-entry"_s, QGuiApplication::desktopFileName()},
                      // Songs change; what was does not pile up in the list of messages.
                      {u"transient"_s, true},
                      {u"category"_s, u"x-gnome.music"_s}};
    if (!message.picture.isEmpty()) {
        hints.insert(u"image-path"_s, QUrl::fromLocalFile(message.picture).toString());
    }
    QDBusMessage call = QDBusMessage::createMethodCall(kName, kPath, kName, u"Notify"_s);
    // The text may hold signs the desktop would read as markup.
    call << QGuiApplication::applicationDisplayName() << m_id << QGuiApplication::desktopFileName()
         << message.title << message.text.toHtmlEscaped() << actions << hints << -1;
    auto* waiting = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [this, waiting] {
        waiting->deleteLater();
        const QDBusPendingReply<uint> reply = *waiting;
        if (reply.isError()) {
            qCInfo(lcPlatform) << "no message shown:" << reply.error().message();
        } else {
            m_id = reply.value();
        }
    });
}

void Notifier::showByPortal(const Message& message)
{
    QList<QVariantMap> buttons;
    for (const auto& [name, words] : message.buttons) {
        buttons.append({{u"label"_s, words}, {u"action"_s, name}});
    }
    QDBusArgument list;
    list.beginArray(QMetaType::fromType<QVariantMap>());
    for (const QVariantMap& button : buttons) {
        list << button;
    }
    list.endArray();
    const QVariantMap content{{u"title"_s, message.title},
                              {u"body"_s, message.text},
                              {u"priority"_s, u"low"_s},
                              {u"default-action"_s, u"default"_s},
                              {u"buttons"_s, QVariant::fromValue(list)}};
    QDBusMessage call =
        QDBusMessage::createMethodCall(kPortal, kPortalPath, kPortalInterface, u"AddNotification"_s);
    call << kSong << content;
    QDBusConnection::sessionBus().asyncCall(call);
}

void Notifier::clear()
{
    QDBusMessage call =
        isInFlatpak()
            ? QDBusMessage::createMethodCall(kPortal, kPortalPath, kPortalInterface, u"RemoveNotification"_s)
            : QDBusMessage::createMethodCall(kName, kPath, kName, u"CloseNotification"_s);
    if (isInFlatpak()) {
        call << kSong;
    } else if (m_id == 0) {
        return;
    } else {
        call << m_id;
        m_id = 0;
    }
    QDBusConnection::sessionBus().asyncCall(call);
}

void Notifier::onAction(uint id, const QString& button)
{
    if (id == m_id && id != 0) {
        Q_EMIT chosen(button);
    }
}

void Notifier::onClosed(uint id, uint /*reason*/)
{
    if (id == m_id) {
        m_id = 0;
    }
}

void Notifier::onPortalAction(const QString& /*id*/, const QString& button,
                              const QVariantList& /*parameters*/)
{
    Q_EMIT chosen(button);
}

#else

Notifier::Notifier(QObject* parent)
    : QObject(parent)
{}

Notifier::~Notifier() = default;

void Notifier::show(const Message& message)
{
    qCDebug(lcPlatform) << "no messages on this desktop:" << message.title;
}

void Notifier::clear() {}
void Notifier::onAction(uint /*id*/, const QString& /*button*/) {}
void Notifier::onClosed(uint /*id*/, uint /*reason*/) {}
void Notifier::onPortalAction(const QString& /*id*/, const QString& /*button*/,
                              const QVariantList& /*parameters*/)
{}

#endif

} // namespace olivia::platform
