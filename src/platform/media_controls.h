#pragma once

#include <QObject>
#include <QStringList>
#include <QUrl>

#include <chrono>
#include <functional>

namespace olivia::platform {

/// What the desktop's media controls show.
struct MediaState
{
    enum class Status
    {
        Stopped,
        Playing,
        Paused,
    };

    Status status = Status::Stopped;
    /// Another number for every song that starts.
    int track = 0;
    QString title{};
    QStringList artists{};
    QString album{};
    /// A picture the desktop can read.
    QUrl picture{};
    /// The page of the song, for sharing it.
    QUrl page{};
    std::chrono::microseconds length{0};
    /// 0 to 1.
    double volume = 1;
    bool canGoNext = false;
    bool canGoPrevious = false;
    bool canSeek = false;
    bool shuffled = false;
    bool repeats = false;

    friend bool operator==(const MediaState&, const MediaState&) = default;
};

/// The media keys and the sound menu of the desktop: shows them what plays, and passes on what
/// they ask for. Does nothing on a desktop without them.
class MediaControls : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MediaControls)

public:
    explicit MediaControls(QObject* parent = nullptr);
    ~MediaControls() override;

    void setState(const MediaState& state);
    [[nodiscard]] const MediaState& state() const { return m_state; }
    /// Asked whenever the desktop wants to know where the song is.
    void setPosition(std::function<std::chrono::microseconds()> position);
    [[nodiscard]] std::chrono::microseconds position() const;

Q_SIGNALS:
    void changed();
    /// The song goes on from another place than expected.
    void jumped(std::chrono::microseconds position);

    void playAsked();
    void pauseAsked();
    void toggleAsked();
    void stopAsked();
    void nextAsked();
    void previousAsked();
    void seekAsked(std::chrono::microseconds position);
    void volumeAsked(double volume);
    void shuffleAsked(bool shuffled);
    void repeatAsked(bool repeats);
    void openAsked(const QString& address);
    void raiseAsked();
    void quitAsked();

private:
    MediaState m_state;
    std::function<std::chrono::microseconds()> m_position;
};

} // namespace olivia::platform
