#pragma once

#include "core/music/picks.h"

#include <QByteArray>
#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QPoint>
#include <QSettings>
#include <QString>
#include <QStringList>

#include <optional>

namespace olivia::core {

/// What the user chose, typed: the one place that reads and writes the settings file. A value
/// that is missing or makes no sense reads as its default.
class Settings : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Settings)

public:
    enum class Theme
    {
        System,
        Light,
        Dark,
        Black, ///< dark, with a black page for OLED screens
    };

    /// How the liked songs are listed.
    enum class LikedOrder
    {
        Latest,
        Title,
        Artist,
    };

    enum class Visualizer
    {
        Mirror,
        Bars,
        Wave,
        Off,
    };

    /// How much of a song's sound is fetched.
    enum class Quality
    {
        Best,
        Medium,
        Low,
    };

    enum class Proxy
    {
        Desktop, ///< what the desktop says
        None,
        ByHand, ///< proxyAddress()
    };

    /// How the small player looks and behaves.
    struct SmallPlayer
    {
        Visualizer look = Visualizer::Mirror;
        /// One row instead of the whole.
        bool slim = false;
        bool upNext = false;
        /// The line of the lyrics that is sung.
        bool lyrics = false;
        bool onTop = true;
        /// Its controls leave when the pointer does.
        bool rests = true;
        /// How much shows through while the pointer is elsewhere, in percent: 0 to kMostClear.
        int clear = 0;
        friend bool operator==(const SmallPlayer&, const SmallPlayer&) = default;
    };
    static constexpr int kMostClear = 80;

    explicit Settings(QObject* parent = nullptr);
    /// The settings in `file`, for tests.
    explicit Settings(const QString& file, QObject* parent = nullptr);
    ~Settings() override;

    [[nodiscard]] QString fileName() const { return m_store.fileName(); }

    /// Dark by default.
    [[nodiscard]] Theme theme() const;
    void setTheme(Theme theme);
    /// The size of text and controls, 1.0 to 1.5.
    [[nodiscard]] double textSize() const;
    void setTextSize(double size);
    /// Whether the window takes its colours from the cover.
    [[nodiscard]] bool coverColours() const;
    void setCoverColours(bool on);
    /// 0 to 100.
    [[nodiscard]] int volume() const;
    void setVolume(int volume);
    /// Mirror by default.
    [[nodiscard]] Visualizer visualizer() const;
    void setVisualizer(Visualizer look);
    /// Whether Now playing shows the words of the song.
    [[nodiscard]] bool showsLyrics() const;
    void setShowsLyrics(bool shows);
    /// The equalizer in its own words; empty until it was used.
    [[nodiscard]] QString equalizer() const;
    void setEqualizer(const QString& text);
    /// Whether every song is made as loud as the others; on by default.
    [[nodiscard]] bool sameLoudness() const;
    void setSameLoudness(bool same);
    /// Whether songs fade into each other; on by default.
    [[nodiscard]] bool fades() const;
    void setFades(bool fades);
    /// Where the sound comes out; empty for what the desktop says.
    [[nodiscard]] QString output() const;
    void setOutput(const QString& id);
    [[nodiscard]] Quality quality() const;
    void setQuality(Quality quality);
    /// Whether the last song goes on by itself when Olivia opens.
    [[nodiscard]] bool startsPlaying() const;
    void setStartsPlaying(bool starts);
    /// Room for songs already heard, in MB; 0 keeps none.
    [[nodiscard]] int heardSpace() const;
    void setHeardSpace(int megabytes);
    static constexpr int kMostHeardSpace = 100000;
    /// Whether the music goes on when the window is closed; on by default.
    [[nodiscard]] bool keepsPlaying() const;
    void setKeepsPlaying(bool keeps);
    /// Whether the desktop says which song plays while the window is not in front; on by default.
    [[nodiscard]] bool tellsSongs() const;
    void setTellsSongs(bool tells);
    /// Whether the listener was told once where a closed window went.
    [[nodiscard]] bool toldOfTray() const;
    void setToldOfTray();
    [[nodiscard]] SmallPlayer smallPlayer() const;
    void setSmallPlayer(const SmallPlayer& small);
    /// Where its corner was last.
    [[nodiscard]] std::optional<QPoint> smallPlace() const;
    void setSmallPlace(QPoint place);
    /// How many songs the listener knows are among those that follow; a mix by default.
    [[nodiscard]] Share share() const;
    void setShare(Share share);
    /// Whether similar songs follow when the queue ends.
    [[nodiscard]] bool goesOn() const;
    void setGoesOn(bool goesOn);
    /// Whether they leave out what was heard today.
    [[nodiscard]] bool leavesOutToday() const;
    void setLeavesOutToday(bool leavesOut);

    /// Whether what is liked and heard decides what is picked; on by default.
    [[nodiscard]] bool learns() const;
    void setLearns(bool learns);
    /// Whether every liked song is kept offline.
    [[nodiscard]] bool keepsLiked() const;
    void setKeepsLiked(bool keeps);
    /// Whether the background moves and pictures fade; on by default.
    /// Whether parts of a song that are not music are passed over.
    [[nodiscard]] bool skipsOther() const;
    void setSkipsOther(bool skips);
    [[nodiscard]] bool moves() const;
    void setMoves(bool moves);
    /// Two letters, or empty for the desktop's region.
    [[nodiscard]] QString country() const;
    /// Browse goes back to the listener's own country with it.
    void setCountry(const QString& country);
    [[nodiscard]] Proxy proxy() const;
    [[nodiscard]] QString proxyAddress() const;
    void setProxy(Proxy proxy, const QString& address);

    /// Whether the listener's folders of music are looked at again when something changes there.
    [[nodiscard]] bool looksForFiles() const;
    void setLooksForFiles(bool looks);

    /// Whether nothing is asked of the internet.
    [[nodiscard]] bool worksOffline() const;
    void setWorksOffline(bool offline);

    /// Whose top songs Browse shows: two letters, or empty for the listener's own country.
    /// Counts a start of the app.
    void noteStart(QDate today);
    /// The day of the first start.
    [[nodiscard]] QDate firstDay() const;
    /// Whether the app may ask for support: not in the first two weeks or the first twenty starts,
    /// whichever is later, and then once a day.
    [[nodiscard]] bool mayRemind(QDate today) const;
    void noteReminded(QDate today);

    [[nodiscard]] LikedOrder likedOrder() const;
    void setLikedOrder(LikedOrder order);
    [[nodiscard]] QString chartCountry() const;
    void setChartCountry(const QString& country);

    /// The latest words searched for, newest first.
    [[nodiscard]] QStringList pastSearches() const;
    void addPastSearch(const QString& words);
    void clearPastSearches();
    static constexpr int kMostPastSearches = 20;
    [[nodiscard]] QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray& geometry);

    /// What is worth taking to another computer.
    [[nodiscard]] QJsonObject toBackup() const;
    void fromBackup(const QJsonObject& backup);

Q_SIGNALS:
    void likedOrderChanged();
    void themeChanged();
    void textSizeChanged();
    void coverColoursChanged();
    void picksChanged();
    void visualizerChanged();
    /// The equalizer, the loudness, the fades or the output.
    void soundChanged();
    void smallPlayerChanged();
    void qualityChanged();
    void heardSpaceChanged();
    void learnsChanged();
    void keepsLikedChanged();
    void skipsOtherChanged();
    void movesChanged();
    void countryChanged();
    void proxyChanged();

private:
    [[nodiscard]] bool store(QStringView key, const QVariant& value);

    QSettings m_store;
};

} // namespace olivia::core
