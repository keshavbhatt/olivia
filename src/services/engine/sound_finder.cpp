#include "services/engine/sound_finder.h"

#include "services/logging.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QUrlQuery>

#include <algorithm>
#include <array>
#include <csignal>
#include <sys/prctl.h>
#include <unistd.h>
#include <utility>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

namespace {

constexpr auto kRunPatience = 40s;
constexpr auto kKillAfter = 3s;
/// An address is not used in its last minutes: a song that begins must also end.
constexpr qint64 kSpareSecs = 15 * 60;

/// The script runtime the engine needs, in the order it prefers them, as it wants it named.
QString scriptRuntime()
{
    struct Runtime
    {
        QLatin1StringView program;
        QLatin1StringView name;
    };
    constexpr std::array<Runtime, 4> kRuntimes{
        {{"deno"_L1, "deno"_L1}, {"node"_L1, "node"_L1}, {"bun"_L1, "bun"_L1}, {"qjs"_L1, "quickjs"_L1}}};
    for (const Runtime& runtime : kRuntimes) {
        QString path =
            QStandardPaths::findExecutable(runtime.program, {QCoreApplication::applicationDirPath()});
        if (path.isEmpty()) {
            path = QStandardPaths::findExecutable(runtime.program);
        }
        if (!path.isEmpty()) {
            return runtime.name + u':' + path;
        }
    }
    qCWarning(lcEngine) << "no script runtime for the engine";
    return {};
}

QProcessEnvironment engineEnvironment()
{
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    // A development run borrows the libraries of a snap, which the engine must not load.
    if (environment.contains(u"OLIVIA_DEV_RUN"_s)) {
        environment.remove(u"LD_LIBRARY_PATH"_s);
    }
    environment.insert(u"PYTHONIOENCODING"_s, u"utf-8"_s);
    return environment;
}

void signalAll(qint64 pid, int signal)
{
    if (pid > 0) {
        ::kill(-static_cast<pid_t>(pid), signal);
    }
}

} // namespace

std::optional<Sound> soundFrom(const QString& songId, const QByteArray& answer)
{
    const QJsonObject object = QJsonDocument::fromJson(answer).object();
    Sound sound;
    sound.songId = songId;
    sound.url = QUrl(object.value(u"url").toString());
    if (!sound.url.isValid() || sound.url.scheme() != u"https"_s) {
        return std::nullopt;
    }
    sound.userAgent = object.value(u"http_headers")[u"User-Agent"].toString();
    const auto timeFrom = [](qint64 secs) {
        return secs > 0 ? QDateTime::fromSecsSinceEpoch(secs) : QDateTime();
    };
    sound.readyAt = timeFrom(object.value(u"available_at").toInteger());
    sound.endsAt = timeFrom(QUrlQuery(sound.url).queryItemValue(u"expire"_s).toLongLong());
    return sound;
}

SoundError soundErrorFrom(const QByteArray& words)
{
    const auto says = [&words](std::initializer_list<QByteArrayView> any) {
        return std::any_of(any.begin(), any.end(),
                           [&words](QByteArrayView one) { return words.contains(one); });
    };
    if (says({"not a bot", "HTTP Error 429", "rate-limited"})) {
        return SoundError::Refused;
    }
    if (says({"unavailable", "not available", "Private video", "removed", "confirm your age", "Premium",
              "members-only"})) {
        return SoundError::Unavailable;
    }
    if (says({"resolve host", "name resolution", "Name or service not known", "Network is unreachable",
              "No route to host", "timed out"})) {
        return SoundError::Offline;
    }
    return SoundError::Unknown;
}

SoundFinder::SoundFinder(Engine& engine, QString cacheFolder, QObject* parent)
    : SoundSource(parent)
    , m_engine(engine)
    , m_cacheFolder(std::move(cacheFolder))
    , m_format(u"bestaudio"_s)
{
    m_rest.setSingleShot(true);
    connect(&m_rest, &QTimer::timeout, this, &SoundFinder::next);
    connect(&m_engine, &Engine::changed, this, &SoundFinder::next);
}

SoundFinder::~SoundFinder()
{
    stopRun();
}

std::optional<Sound> SoundFinder::known(const QString& songId) const
{
    const auto sound = m_known.constFind(songId);
    if (sound == m_known.constEnd() ||
        (sound->endsAt.isValid() && QDateTime::currentDateTime().secsTo(sound->endsAt) <= kSpareSecs)) {
        return std::nullopt;
    }
    return *sound;
}

void SoundFinder::find(const QString& songId)
{
    if (const std::optional<Sound> sound = known(songId)) {
        m_wanted.clear();
        Q_EMIT found(*sound);
        next();
        return;
    }
    m_wanted = songId;
    if (!m_running.isEmpty() && m_running != songId) {
        giveWay();
    }
    next();
}

void SoundFinder::giveWay()
{
    if (m_running == m_lastRunning) {
        m_last = m_running;
    }
    stopRun();
}

void SoundFinder::stopFinding()
{
    if (!m_wanted.isEmpty() && m_running == m_wanted) {
        giveWay();
    }
    m_wanted.clear();
    next();
}

void SoundFinder::prepare(const QStringList& songIds)
{
    m_ahead = songIds;
    next();
}

void SoundFinder::prepareLast(const QString& songId)
{
    m_last = songId;
    next();
}

void SoundFinder::forget(const QString& songId)
{
    m_known.remove(songId);
}

void SoundFinder::next()
{
    if (!m_running.isEmpty()) {
        return;
    }
    if (m_engine.state() != Engine::State::Ready) {
        if (m_engine.state() == Engine::State::Missing && m_engine.problem() != Engine::Problem::None &&
            !m_wanted.isEmpty()) {
            const SoundError error =
                m_engine.problem() == Engine::Problem::Offline ? SoundError::Offline : SoundError::Engine;
            Q_EMIT failed(std::exchange(m_wanted, {}), error);
        }
        return;
    }
    if (!m_wanted.isEmpty()) {
        run(m_wanted);
        return;
    }
    while (!m_ahead.isEmpty() && !isResting()) {
        const QString songId = m_ahead.takeFirst();
        if (!known(songId)) {
            run(songId);
            return;
        }
    }
    if (!m_last.isEmpty() && !isResting()) {
        const QString songId = std::exchange(m_last, {});
        if (known(songId)) {
            Q_EMIT prepared(songId);
        } else {
            m_lastRunning = songId;
            run(songId);
        }
    }
}

QStringList SoundFinder::arguments(const QString& songId) const
{
    static const QString kRuntime = scriptRuntime();
    QStringList arguments{u"--ignore-config"_s,
                          u"--no-playlist"_s,
                          u"--no-warnings"_s,
                          u"--cache-dir"_s,
                          m_cacheFolder,
                          u"--extractor-args"_s,
                          u"youtube:skip=hls,dash,translated_subs"_s,
                          u"--format"_s,
                          m_format,
                          u"--print"_s,
                          u"%(.{url,http_headers,available_at})j"_s};
    if (!m_proxy.isEmpty()) {
        arguments << u"--proxy"_s << m_proxy;
    }
    if (!kRuntime.isEmpty()) {
        arguments << u"--js-runtimes"_s << kRuntime;
    }
    arguments << u"--"_s << u"https://music.youtube.com/watch?v="_s + songId;
    return arguments;
}

void SoundFinder::setFormat(const QString& format)
{
    if (format != m_format) {
        m_format = format;
        m_known.clear();
    }
}

void SoundFinder::setProxy(const QString& address)
{
    if (address != m_proxy) {
        m_proxy = address;
        // An address is only good for the way it was asked for.
        m_known.clear();
    }
}

void SoundFinder::run(const QString& songId)
{
    m_running = songId;
    m_process = new QProcess(this);
    m_process->setProcessEnvironment(engineEnvironment());
    // A group of its own, so that what the engine starts ends with it.
    m_process->setChildProcessModifier([] {
        ::setpgid(0, 0);
        ::prctl(PR_SET_PDEATHSIG, SIGTERM);
    });
    connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        onEnded(status == QProcess::NormalExit && code == 0);
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            qCWarning(lcEngine) << "the engine does not start:" << m_process->errorString();
            m_process->deleteLater();
            onFailed(std::exchange(m_running, {}), SoundError::Engine);
        }
    });
    QTimer::singleShot(kRunPatience, m_process, [this, songId] {
        if (m_running == songId) {
            stopRun();
            onFailed(songId, SoundError::Offline);
        }
    });
    m_process->setStandardInputFile(QProcess::nullDevice());
    m_process->start(m_engine.program(), arguments(songId));
}

void SoundFinder::stopRun()
{
    m_running.clear();
    QProcess* process = std::exchange(m_process, nullptr);
    if (process == nullptr || process->state() == QProcess::NotRunning) {
        return;
    }
    process->disconnect(this);
    // It lives on by itself until it has ended.
    process->setParent(nullptr);
    connect(process, &QProcess::finished, process, &QObject::deleteLater);
    const qint64 pid = process->processId();
    signalAll(pid, SIGTERM);
    QTimer::singleShot(kKillAfter, process, [pid] { signalAll(pid, SIGKILL); });
}

void SoundFinder::onEnded(bool ok)
{
    const QString songId = std::exchange(m_running, {});
    m_lastRunning.clear();
    QProcess* process = std::exchange(m_process, nullptr);
    process->deleteLater();
    const std::optional<Sound> sound =
        ok ? soundFrom(songId, process->readAllStandardOutput()) : std::nullopt;
    if (!sound) {
        const QByteArray words = process->readAllStandardError();
        qCWarning(lcEngine).noquote() << "no sound for" << songId << words.trimmed().right(300);
        onFailed(songId, soundErrorFrom(words));
        return;
    }
    m_nextRest = kFirstRest;
    m_known.insert(songId, *sound);
    if (songId == m_wanted) {
        m_wanted.clear();
        Q_EMIT found(*sound);
    } else {
        Q_EMIT prepared(songId);
    }
    next();
}

void SoundFinder::onFailed(const QString& songId, SoundError error)
{
    if (error == SoundError::Refused) {
        m_rest.start(m_nextRest);
        m_nextRest = std::min(m_nextRest * 2, kLongestRest);
    }
    if (error == SoundError::Engine) {
        m_ahead.clear();
    }
    if (songId == m_wanted) {
        m_wanted.clear();
        Q_EMIT failed(songId, error);
    } else {
        Q_EMIT notPrepared(songId, error);
    }
    next();
}

} // namespace olivia::services
