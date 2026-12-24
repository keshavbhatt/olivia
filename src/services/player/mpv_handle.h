#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QVariant>

#include <atomic>
#include <mpv/client.h>
#include <utility>

namespace olivia::services {

class MpvLibrary;

/// One mpv player, owned by a QObject. mpv's wakeup callback posts a queued call to this
/// object's thread, which then takes every waiting event and turns it into a signal: nothing
/// polls, and every signal arrives on the thread the object lives in. Commands and property
/// writes are asynchronous, so no call here waits on the player.
class MpvHandle : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MpvHandle)

public:
    using Options = QList<std::pair<QByteArray, QByteArray>>;

    /// How a file ended (mpv_event_end_file).
    struct EndFile
    {
        mpv_end_file_reason reason = MPV_END_FILE_REASON_EOF;
        int error = 0;
        qint64 entryId = 0;
        int insertedEntries = 0;
    };

    explicit MpvHandle(QObject* parent = nullptr);
    /// The player is shut down on a pool thread, as libmpv may take a moment to let go of a
    /// stuck network stream.
    ~MpvHandle() override;

    /// Starts the player with these options; false when libmpv is missing or refuses one, and
    /// errorText() says why. A name starting with '?' is
    /// optional: an mpv that does not know it is used without it.
    bool create(const Options& options);
    [[nodiscard]] bool isValid() const { return m_handle != nullptr; }
    /// For the visualizer, which needs the player itself.
    [[nodiscard]] mpv_handle* raw() const { return m_handle; }
    [[nodiscard]] const MpvLibrary* library() const { return m_library; }
    [[nodiscard]] QString errorText() const { return m_error; }

    /// Writes a property; a failure is only logged.
    void setProperty(const char* name, const QVariant& value);
    /// Runs a command; the answer arrives as commandFinished() with the returned id.
    quint64 command(const QVariantList& args);
    /// Watches a property: propertyChanged() now and on every change.
    void observe(const char* name);
    /// mpv's own messages at this level and above arrive as logMessage().
    void requestLog(const char* minLevel);

    /// Text of an mpv error code.
    [[nodiscard]] QString errorString(int error) const;

Q_SIGNALS:
    void propertyChanged(const QString& name, const QVariant& value);
    void fileStarted();
    void fileLoaded();
    void playbackRestarted();
    void fileEnded(const olivia::services::MpvHandle::EndFile& end);
    void commandFinished(quint64 id, int error, const QVariant& result);
    void logMessage(const QString& level, const QString& prefix, const QString& text);
    void shutdownRequested();

private:
    static void wakeup(void* data);
    void drain();
    void dispatch(const mpv_event& event);

    const MpvLibrary* m_library = nullptr;
    mpv_handle* m_handle = nullptr;
    QString m_error;
    std::atomic_bool m_wakePending{false};
    quint64 m_nextReply = 1;
};

/// The Qt value of an mpv node.
namespace mpvnode {
[[nodiscard]] QVariant toVariant(const mpv_node& node);
}

} // namespace olivia::services

Q_DECLARE_METATYPE(olivia::services::MpvHandle::EndFile)
