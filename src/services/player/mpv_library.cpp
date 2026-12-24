#include "services/player/mpv_library.h"

#include "services/logging.h"

#include <clocale>
#include <memory>
#include <type_traits>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

/// libmpv.so.2: the soname of client API 2.x.
constexpr int kSoVersion = 2;
constexpr unsigned long kApiMajor = MPV_CLIENT_API_VERSION >> 16U;

QString& loadError()
{
    static QString error;
    return error;
}

QString apiText(unsigned long version)
{
    return QString::number(version >> 16U) + u'.' + QString::number(version & 0xFFFFU);
}

} // namespace

const MpvLibrary* MpvLibrary::instance()
{
    static const std::unique_ptr<MpvLibrary> kLibrary = [] {
        std::unique_ptr<MpvLibrary> library(new MpvLibrary);
        const QString error = library->open();
        if (error.isEmpty()) {
            qCInfo(lcPlayer) << "player library" << library->fileName();
            return library;
        }
        qCWarning(lcPlayer) << "no player library:" << error;
        loadError() = error;
        return std::unique_ptr<MpvLibrary>();
    }();
    return kLibrary.get();
}

QString MpvLibrary::lastError()
{
    return instance() == nullptr ? loadError() : QString();
}

QString MpvLibrary::open()
{
    const QString own = qEnvironmentVariable("OLIVIA_LIBMPV");
    if (!own.isEmpty()) {
        m_library.setFileName(own);
        m_library.load();
    } else {
        m_library.setFileNameAndVersion(u"mpv"_s, kSoVersion);
        m_library.load();
    }
    if (!m_library.isLoaded()) {
        return m_library.errorString();
    }

    QStringList missing;
    const auto resolve = [this, &missing](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(m_library.resolve(name));
        if (function == nullptr) {
            missing.append(QString::fromLatin1(name));
        }
    };
    resolve(m_api.clientApiVersion, "mpv_client_api_version");
    resolve(m_api.errorString, "mpv_error_string");
    resolve(m_api.create, "mpv_create");
    resolve(m_api.initialize, "mpv_initialize");
    resolve(m_api.terminateDestroy, "mpv_terminate_destroy");
    resolve(m_api.setOptionString, "mpv_set_option_string");
    resolve(m_api.setPropertyAsync, "mpv_set_property_async");
    resolve(m_api.observeProperty, "mpv_observe_property");
    resolve(m_api.commandNodeAsync, "mpv_command_node_async");
    resolve(m_api.waitEvent, "mpv_wait_event");
    resolve(m_api.setWakeupCallback, "mpv_set_wakeup_callback");
    resolve(m_api.requestLogMessages, "mpv_request_log_messages");
    const auto resolveOptional = [this](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(m_library.resolve(name));
    };
    resolveOptional(m_api.renderCreate, "mpv_render_context_create");
    resolveOptional(m_api.renderFree, "mpv_render_context_free");
    resolveOptional(m_api.renderRender, "mpv_render_context_render");
    resolveOptional(m_api.renderSetUpdateCallback, "mpv_render_context_set_update_callback");
    resolveOptional(m_api.renderUpdate, "mpv_render_context_update");
    if (!missing.isEmpty()) {
        return m_library.fileName() + u" lacks "_s + missing.join(u", "_s);
    }

    const unsigned long found = m_api.clientApiVersion();
    if (found >> 16U != kApiMajor) {
        return m_library.fileName() + u" has client API "_s + apiText(found) + u", the app needs "_s +
               apiText(MPV_CLIENT_API_VERSION);
    }
    return {};
}

mpv_handle* MpvLibrary::createHandle() const
{
    std::setlocale(LC_NUMERIC, "C");
    return m_api.create();
}

} // namespace olivia::services
