#include "app/commands.h"

#include "services/catalogue/links.h"
#include "services/files/own_files.h"
#include "services/playback/playback.h"
#include "ui/music.h"
#include "ui/shell/main_window.h"
#include "ui/small/small_player.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonArray>
#include <QUrl>

#include <array>

using namespace Qt::StringLiterals;

namespace olivia::app {

using Action = Command::Action;

namespace {

struct ActionOption
{
    Action action;
    QStringView name;
    const char* help;
};

constexpr std::array kActions{
    ActionOption{
        .action = Action::Play, .name = u"play", .help = QT_TRANSLATE_NOOP("main", "Go on playing.")},
    ActionOption{
        .action = Action::Pause, .name = u"pause", .help = QT_TRANSLATE_NOOP("main", "Pause the music.")},
    ActionOption{.action = Action::Toggle,
                 .name = u"play-pause",
                 .help = QT_TRANSLATE_NOOP("main", "Pause the music, or go on.")},
    ActionOption{
        .action = Action::Next, .name = u"next", .help = QT_TRANSLATE_NOOP("main", "Go to the next song.")},
    ActionOption{.action = Action::Previous,
                 .name = u"previous",
                 .help = QT_TRANSLATE_NOOP("main", "Go to the song before.")},
};
const QString kSmall = u"small-player"_s;
const QString kHidden = u"hidden"_s;

QString words(const char* text)
{
    return QCoreApplication::translate("main", text);
}

void act(Action action, services::Playback& playback)
{
    switch (action) {
    case Action::None:
        break;
    case Action::Play:
        playback.player().resume();
        break;
    case Action::Pause:
        playback.player().pause();
        break;
    case Action::Toggle:
        playback.player().toggle();
        break;
    case Action::Next:
        playback.next();
        break;
    case Action::Previous:
        playback.previous();
        break;
    }
}

} // namespace

QJsonObject Command::toJson() const
{
    return {{u"command"_s, u"run"_s},
            {u"action"_s, static_cast<int>(action)},
            {u"open"_s, QJsonArray::fromStringList(open)},
            {u"smallPlayer"_s, smallPlayer},
            {u"hidden"_s, hidden}};
}

Command Command::from(const QJsonObject& json)
{
    Command command{.smallPlayer = json.value(u"smallPlayer"_s).toBool(),
                    .hidden = json.value(u"hidden"_s).toBool()};
    const int action = json.value(u"action"_s).toInt();
    if (action >= 0 && action <= static_cast<int>(Action::Previous)) {
        command.action = static_cast<Action>(action);
    }
    const QJsonArray open = json.value(u"open"_s).toArray();
    for (const QJsonValue& one : open) {
        command.open.append(one.toString());
    }
    return command;
}

void addCommandOptions(QCommandLineParser& parser)
{
    for (const ActionOption& option : kActions) {
        parser.addOption(QCommandLineOption(option.name.toString(), words(option.help)));
    }
    parser.addOption(QCommandLineOption(kSmall, words(QT_TRANSLATE_NOOP("main", "Open the small player."))));
    parser.addOption(QCommandLineOption(
        kHidden, words(QT_TRANSLATE_NOOP("main", "Start by the clock, without opening a window."))));
    parser.addPositionalArgument(
        words(QT_TRANSLATE_NOOP("main", "music")),
        words(QT_TRANSLATE_NOOP("main", "Music files, folders, or links to YouTube Music.")),
        u"[music...]"_s);
}

Command commandIn(const QCommandLineParser& parser)
{
    Command command{.smallPlayer = parser.isSet(kSmall), .hidden = parser.isSet(kHidden)};
    for (const ActionOption& option : kActions) {
        if (parser.isSet(option.name.toString())) {
            command.action = option.action;
        }
    }
    const QStringList given = parser.positionalArguments();
    for (const QString& one : given) {
        if (const QUrl url(one); url.isLocalFile()) {
            command.open.append(url.toLocalFile());
        } else if (services::linkIn(one) && !QFileInfo::exists(one)) {
            command.open.append(one);
        } else {
            command.open.append(QFileInfo(one).absoluteFilePath());
        }
    }
    return command;
}

void run(const Command& command, const ui::Music& music, ui::MainWindow& window)
{
    QStringList files;
    for (const QString& one : command.open) {
        if (const auto link = services::linkIn(one); link && !one.startsWith(u'/')) {
            window.openLink(*link);
        } else {
            files.append(one);
        }
    }
    if (!files.isEmpty()) {
        music.files.open(files);
    }
    act(command.action, music.playback);
    const bool small = window.smallPlayer() != nullptr && window.smallPlayer()->isVisible();
    if (command.smallPlayer) {
        window.openSmallPlayer();
    } else if (command.action == Action::None && !command.hidden && (!small || command.open.isEmpty())) {
        window.bringForward();
    }
}

} // namespace olivia::app
