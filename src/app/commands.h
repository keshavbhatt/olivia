#pragma once

#include <QJsonObject>
#include <QStringList>

#include <optional>

class QCommandLineParser;

namespace olivia::services {
class Playback;
}

namespace olivia::ui {
class MainWindow;
struct Music;
} // namespace olivia::ui

namespace olivia::app {

/// What a start of Olivia asks for. A second start hands it to the one that runs.
struct Command
{
    enum class Action
    {
        None,
        Play,
        Pause,
        Toggle,
        Next,
        Previous,
    };

    Action action = Action::None;
    /// Files, folders and links to play or show.
    QStringList open{};
    bool smallPlayer = false;
    /// By the clock, without a window.
    bool hidden = false;

    [[nodiscard]] QJsonObject toJson() const;
    [[nodiscard]] static Command from(const QJsonObject& json);
    friend bool operator==(const Command&, const Command&) = default;
};

/// Adds the options and the arguments that commandIn() reads.
void addCommandOptions(QCommandLineParser& parser);
/// File names become whole paths: the running Olivia is in another folder.
[[nodiscard]] Command commandIn(const QCommandLineParser& parser);
void run(const Command& command, const ui::Music& music, ui::MainWindow& window);

} // namespace olivia::app
