#include "services/player/mpv_handle.h"

#include "services/logging.h"
#include "services/player/mpv_library.h"

#include <QMetaType>
#include <QPointer>
#include <QThreadPool>

#include <deque>
#include <vector>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

/// Builds an mpv_node tree from a QVariant and keeps every byte it points to alive for as long
/// as the builder lives. mpv copies what it is given, so a builder on the stack is enough.
class NodeBuilder
{
public:
    mpv_node build(const QVariant& value)
    {
        mpv_node node{};
        switch (value.metaType().id()) {
        case QMetaType::Bool:
            node.format = MPV_FORMAT_FLAG;
            node.u.flag = value.toBool() ? 1 : 0;
            break;
        case QMetaType::Int:
        case QMetaType::UInt:
        case QMetaType::LongLong:
        case QMetaType::ULongLong:
            node.format = MPV_FORMAT_INT64;
            node.u.int64 = value.toLongLong();
            break;
        case QMetaType::Double:
        case QMetaType::Float:
            node.format = MPV_FORMAT_DOUBLE;
            node.u.double_ = value.toDouble();
            break;
        case QMetaType::QVariantList:
        case QMetaType::QStringList:
            node.format = MPV_FORMAT_NODE_ARRAY;
            node.u.list = list(value.toList(), {});
            break;
        case QMetaType::QVariantMap: {
            const QVariantMap map = value.toMap();
            node.format = MPV_FORMAT_NODE_MAP;
            node.u.list = list(map.values(), map.keys());
            break;
        }
        case QMetaType::UnknownType:
            node.format = MPV_FORMAT_NONE;
            break;
        default:
            node.format = MPV_FORMAT_STRING;
            node.u.string = text(value.metaType().id() == QMetaType::QByteArray ? value.toByteArray()
                                                                                : value.toString().toUtf8());
            break;
        }
        return node;
    }

private:
    char* text(const QByteArray& bytes)
    {
        m_texts.push_back(bytes);
        return m_texts.back().data();
    }

    mpv_node_list* list(const QVariantList& values, const QStringList& keys)
    {
        std::vector<mpv_node>& nodes = m_nodes.emplace_back();
        nodes.reserve(static_cast<size_t>(values.size()));
        for (const QVariant& value : values) {
            nodes.push_back(build(value));
        }
        mpv_node_list& out = m_lists.emplace_back();
        out.num = static_cast<int>(nodes.size());
        out.values = nodes.data();
        if (!keys.isEmpty()) {
            std::vector<char*>& names = m_keys.emplace_back();
            for (const QString& key : keys) {
                names.push_back(text(key.toUtf8()));
            }
            out.keys = names.data();
        }
        return &out;
    }

    // Deques: elements never move once added, so the pointers handed to mpv stay good.
    std::deque<QByteArray> m_texts;
    std::deque<std::vector<mpv_node>> m_nodes;
    std::deque<std::vector<char*>> m_keys;
    std::deque<mpv_node_list> m_lists;
};

} // namespace

QVariant mpvnode::toVariant(const mpv_node& node)
{
    switch (node.format) {
    case MPV_FORMAT_STRING:
    case MPV_FORMAT_OSD_STRING:
        return QString::fromUtf8(node.u.string);
    case MPV_FORMAT_FLAG:
        return node.u.flag != 0;
    case MPV_FORMAT_INT64:
        return static_cast<qlonglong>(node.u.int64);
    case MPV_FORMAT_DOUBLE:
        return node.u.double_;
    case MPV_FORMAT_NODE_ARRAY: {
        QVariantList out;
        for (int i = 0; i < node.u.list->num; ++i) {
            out.append(toVariant(node.u.list->values[i]));
        }
        return out;
    }
    case MPV_FORMAT_NODE_MAP: {
        QVariantMap out;
        for (int i = 0; i < node.u.list->num; ++i) {
            out.insert(QString::fromUtf8(node.u.list->keys[i]), toVariant(node.u.list->values[i]));
        }
        return out;
    }
    default:
        return {};
    }
}

MpvHandle::MpvHandle(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<MpvHandle::EndFile>();
}

MpvHandle::~MpvHandle()
{
    if (m_handle == nullptr) {
        return;
    }
    const MpvLibrary::Api& api = m_library->api();
    // After this returns mpv calls wakeup() no more, so no queued call can reach a dead object.
    api.setWakeupCallback(m_handle, nullptr, nullptr);
    mpv_handle* handle = std::exchange(m_handle, nullptr);
    const auto destroy = api.terminateDestroy;
    QThreadPool::globalInstance()->start([destroy, handle] { destroy(handle); });
}

bool MpvHandle::create(const Options& options)
{
    if (m_handle != nullptr) {
        return true;
    }
    m_library = MpvLibrary::instance();
    if (m_library == nullptr) {
        m_error = MpvLibrary::lastError();
        return false;
    }
    const MpvLibrary::Api& api = m_library->api();
    mpv_handle* handle = m_library->createHandle();
    if (handle == nullptr) {
        m_error = u"libmpv could not create a player"_s;
        return false;
    }
    for (const auto& [given, value] : options) {
        // A leading '?' marks an option an older or newer libmpv may not know: skipped then.
        const bool optional = given.startsWith('?');
        const QByteArray name = optional ? given.mid(1) : given;
        const int result = api.setOptionString(handle, name.constData(), value.constData());
        if (result < 0 && optional) {
            qCDebug(lcPlayer) << "mpv option skipped:" << name << api.errorString(result);
        } else if (result < 0) {
            m_error = QString::fromUtf8(name) + u": "_s + QString::fromUtf8(api.errorString(result));
            api.terminateDestroy(handle);
            return false;
        }
    }
    const int started = api.initialize(handle);
    if (started < 0) {
        m_error = QString::fromUtf8(api.errorString(started));
        api.terminateDestroy(handle);
        return false;
    }
    m_handle = handle;
    api.setWakeupCallback(m_handle, &MpvHandle::wakeup, this);
    return true;
}

void MpvHandle::wakeup(void* data)
{
    auto* self = static_cast<MpvHandle*>(data);
    if (!self->m_wakePending.exchange(true)) {
        QMetaObject::invokeMethod(self, &MpvHandle::drain, Qt::QueuedConnection);
    }
}

void MpvHandle::drain()
{
    m_wakePending = false;
    const QPointer<MpvHandle> alive(this);
    while (alive && m_handle != nullptr) {
        const mpv_event* event = m_library->api().waitEvent(m_handle, 0);
        if (event == nullptr || event->event_id == MPV_EVENT_NONE) {
            break;
        }
        dispatch(*event);
    }
}

void MpvHandle::dispatch(const mpv_event& event)
{
    switch (event.event_id) {
    case MPV_EVENT_PROPERTY_CHANGE: {
        const auto* property = static_cast<const mpv_event_property*>(event.data);
        QVariant value;
        if (property->format == MPV_FORMAT_NODE) {
            value = mpvnode::toVariant(*static_cast<const mpv_node*>(property->data));
        }
        Q_EMIT propertyChanged(QString::fromUtf8(property->name), value);
        break;
    }
    case MPV_EVENT_COMMAND_REPLY: {
        const auto* reply = static_cast<const mpv_event_command*>(event.data);
        Q_EMIT commandFinished(event.reply_userdata, event.error, mpvnode::toVariant(reply->result));
        break;
    }
    case MPV_EVENT_SET_PROPERTY_REPLY:
        if (event.error < 0) {
            qCDebug(lcPlayer) << "property not set:" << errorString(event.error);
        }
        break;
    case MPV_EVENT_START_FILE:
        Q_EMIT fileStarted();
        break;
    case MPV_EVENT_FILE_LOADED:
        Q_EMIT fileLoaded();
        break;
    case MPV_EVENT_PLAYBACK_RESTART:
        Q_EMIT playbackRestarted();
        break;
    case MPV_EVENT_END_FILE: {
        const auto* end = static_cast<const mpv_event_end_file*>(event.data);
        Q_EMIT fileEnded(EndFile{.reason = end->reason,
                                 .error = end->error,
                                 .entryId = end->playlist_entry_id,
                                 .insertedEntries = end->playlist_insert_num_entries});
        break;
    }
    case MPV_EVENT_LOG_MESSAGE: {
        const auto* message = static_cast<const mpv_event_log_message*>(event.data);
        Q_EMIT logMessage(QString::fromUtf8(message->level), QString::fromUtf8(message->prefix),
                          QString::fromUtf8(message->text).trimmed());
        break;
    }
    case MPV_EVENT_SHUTDOWN:
        Q_EMIT shutdownRequested();
        break;
    default:
        break;
    }
}

void MpvHandle::setProperty(const char* name, const QVariant& value)
{
    if (m_handle == nullptr) {
        return;
    }
    NodeBuilder builder;
    mpv_node node = builder.build(value);
    const int result = m_library->api().setPropertyAsync(m_handle, 0, name, MPV_FORMAT_NODE, &node);
    if (result < 0) {
        qCDebug(lcPlayer) << "cannot set" << name << errorString(result);
    }
}

quint64 MpvHandle::command(const QVariantList& args)
{
    if (m_handle == nullptr) {
        return 0;
    }
    const quint64 id = m_nextReply++;
    NodeBuilder builder;
    mpv_node node = builder.build(QVariant(args));
    const int result = m_library->api().commandNodeAsync(m_handle, id, &node);
    if (result < 0) {
        qCDebug(lcPlayer) << "command refused" << args << errorString(result);
        // Answer anyway, so a caller waiting for the id is not left waiting.
        QMetaObject::invokeMethod(
            this, [this, id, result] { Q_EMIT commandFinished(id, result, {}); }, Qt::QueuedConnection);
    }
    return id;
}

void MpvHandle::observe(const char* name)
{
    if (m_handle == nullptr) {
        return;
    }
    m_library->api().observeProperty(m_handle, 0, name, MPV_FORMAT_NODE);
}

void MpvHandle::requestLog(const char* minLevel)
{
    if (m_handle != nullptr) {
        m_library->api().requestLogMessages(m_handle, minLevel);
    }
}

QString MpvHandle::errorString(int error) const
{
    if (m_library == nullptr) {
        return QString::number(error);
    }
    return QString::fromUtf8(m_library->api().errorString(error));
}

} // namespace olivia::services
