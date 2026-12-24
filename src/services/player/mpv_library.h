#pragma once

#include <QLibrary>
#include <QString>

#include <mpv/client.h>
#include <mpv/render.h>

namespace olivia::services {

/// libmpv, found and opened while the app runs (dlopen on Linux), so the app starts and
/// everything but playing works without it. The file is libmpv.so.2 from the loader's search
/// path, or the one named in the environment variable OLIVIA_LIBMPV.
class MpvLibrary
{
public:
    /// The client functions the app calls, resolved from the library.
    struct Api
    {
        decltype(&mpv_client_api_version) clientApiVersion = nullptr;
        decltype(&mpv_error_string) errorString = nullptr;
        decltype(&mpv_create) create = nullptr;
        decltype(&mpv_initialize) initialize = nullptr;
        decltype(&mpv_terminate_destroy) terminateDestroy = nullptr;
        decltype(&mpv_set_option_string) setOptionString = nullptr;
        decltype(&mpv_set_property_async) setPropertyAsync = nullptr;
        decltype(&mpv_observe_property) observeProperty = nullptr;
        decltype(&mpv_command_node_async) commandNodeAsync = nullptr;
        decltype(&mpv_wait_event) waitEvent = nullptr;
        decltype(&mpv_set_wakeup_callback) setWakeupCallback = nullptr;
        decltype(&mpv_request_log_messages) requestLogMessages = nullptr;
        /// Only for the visualizer: null when the library lacks them.
        decltype(&mpv_render_context_create) renderCreate = nullptr;
        decltype(&mpv_render_context_free) renderFree = nullptr;
        decltype(&mpv_render_context_render) renderRender = nullptr;
        decltype(&mpv_render_context_set_update_callback) renderSetUpdateCallback = nullptr;
        decltype(&mpv_render_context_update) renderUpdate = nullptr;

        [[nodiscard]] bool hasRender() const
        {
            return renderCreate != nullptr && renderFree != nullptr && renderRender != nullptr &&
                   renderSetUpdateCallback != nullptr && renderUpdate != nullptr;
        }
    };

    /// Opened on the first call; null when there is no usable library (see lastError()).
    [[nodiscard]] static const MpvLibrary* instance();
    /// Why instance() is null; empty when it is not.
    [[nodiscard]] static QString lastError();

    [[nodiscard]] const Api& api() const { return m_api; }
    [[nodiscard]] QString fileName() const { return m_library.fileName(); }
    /// A new player handle, or null. Sets LC_NUMERIC to "C" first, which libmpv refuses to
    /// work without and which QCoreApplication changes to the user's locale.
    [[nodiscard]] mpv_handle* createHandle() const;
    MpvLibrary(const MpvLibrary&) = delete;
    MpvLibrary& operator=(const MpvLibrary&) = delete;
    MpvLibrary(MpvLibrary&&) = delete;
    MpvLibrary& operator=(MpvLibrary&&) = delete;
    ~MpvLibrary() = default;

private:
    MpvLibrary() = default;
    /// Opens the library and resolves every function of Api; the reason on failure.
    [[nodiscard]] QString open();

    QLibrary m_library;
    Api m_api;
};

} // namespace olivia::services
