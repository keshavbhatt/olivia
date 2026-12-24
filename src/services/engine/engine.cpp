#include "services/engine/engine.h"

#include "services/engine/engine_release.h"
#include "services/logging.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSaveFile>
#include <QSysInfo>

#include <chrono>
#include <utility>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

namespace {

constexpr auto kPatience = 30s;
constexpr auto kWake = 30min;
constexpr qint64 kDaySecs = 24 * 60 * 60;
constexpr qint64 kMostBytes = 300LL * 1024 * 1024;
constexpr auto kMayRun = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;

QString fileForThisComputer()
{
    return engine_release::fileName(QSysInfo::currentCpuArchitecture());
}

} // namespace

Engine::Engine(QNetworkAccessManager& network, QString folder, QUrl releases, QObject* parent)
    : QObject(parent)
    , m_network(network)
    , m_folder(std::move(folder))
    , m_releases(std::move(releases))
{
    // Short steps in place of one long timer, which would stand still while the computer sleeps.
    m_daily.setInterval(kWake);
    connect(&m_daily, &QTimer::timeout, this, [this] {
        if (isDue()) {
            look();
        }
    });
}

Engine::~Engine()
{
    if (m_reply != nullptr) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
    }
}

QString Engine::program() const
{
    return m_folder + u"/engine"_s;
}

QDateTime Engine::checked() const
{
    return QFileInfo(m_folder + u"/version"_s).lastModified();
}

bool Engine::isDue() const
{
    const QDateTime looked = checked();
    return m_state != State::Ready || !looked.isValid() ||
           looked.secsTo(QDateTime::currentDateTime()) >= kDaySecs;
}

void Engine::start()
{
    QDir().mkpath(m_folder);
    QFile note(m_folder + u"/version"_s);
    if (QFileInfo(program()).isExecutable() && note.open(QIODevice::ReadOnly)) {
        m_version = QString::fromUtf8(note.readAll()).trimmed();
        m_state = State::Ready;
        Q_EMIT changed();
    }
    m_daily.start();
    if (isDue()) {
        look();
    }
}

void Engine::setOffline(bool offline)
{
    m_offline = offline;
    if (!offline && m_daily.isActive() && isDue()) {
        look();
    }
}

void Engine::look()
{
    if (m_reply != nullptr || m_offline) {
        return;
    }
    m_problem = Problem::None;
    m_fetched = 0;
    m_total = 0;
    if (m_state != State::Ready) {
        m_state = State::Fetching;
    }
    if (fileForThisComputer().isEmpty()) {
        fail(Problem::Unsupported, QSysInfo::currentCpuArchitecture());
        return;
    }
    get(engine_release::latestUrl(m_releases), false, [this](QNetworkReply& reply) {
        const QUrl release = reply.attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        const QString newest = engine_release::versionFrom(release);
        if (newest.isEmpty()) {
            fail(Problem::Unknown, u"no version in the answer"_s);
        } else if (m_state == State::Ready && !engine_release::isNewer(newest, m_version)) {
            noteVersion(m_version);
            Q_EMIT changed();
        } else {
            askForSums(newest);
        }
    });
    Q_EMIT changed();
}

void Engine::get(const QUrl& url, bool follow, const std::function<void(QNetworkReply&)>& then)
{
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         follow ? QNetworkRequest::NoLessSafeRedirectPolicy
                                : QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(kPatience);
    m_reply = m_network.get(request);
    connect(m_reply, &QNetworkReply::finished, this, [this, then] {
        QNetworkReply* reply = std::exchange(m_reply, nullptr);
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            then(*reply);
            return;
        }
        const bool answered = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid();
        const bool full = m_file != nullptr && m_file->error() != QFileDevice::NoError;
        fail(full ? Problem::Disk : (answered ? Problem::Unknown : Problem::Offline), reply->errorString());
    });
}

void Engine::askForSums(const QString& version)
{
    get(engine_release::sumsUrl(m_releases, version), true, [this, version](QNetworkReply& reply) {
        const QByteArray sum = engine_release::sumFor(reply.readAll(), fileForThisComputer());
        if (sum.isEmpty()) {
            fail(Problem::Unsupported, u"no checksum for this computer"_s);
        } else {
            fetch(version, sum);
        }
    });
}

void Engine::fetch(const QString& version, const QByteArray& sum)
{
    m_file = std::make_unique<QSaveFile>(program());
    if (!m_file->open(QIODevice::WriteOnly)) {
        fail(Problem::Disk, m_file->errorString());
        return;
    }
    m_hash.reset();
    get(engine_release::fileUrl(m_releases, version, fileForThisComputer()), true,
        [this, version, sum](QNetworkReply& reply) {
            const QByteArray rest = reply.readAll();
            m_hash.addData(rest);
            m_file->write(rest);
            install(version, sum);
        });
    connect(m_reply, &QNetworkReply::readyRead, this, &Engine::take);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 done, qint64 total) {
        m_fetched = done;
        m_total = qMax<qint64>(0, total);
        Q_EMIT changed();
    });
}

void Engine::take()
{
    const QByteArray bytes = m_reply->readAll();
    m_hash.addData(bytes);
    if (m_file->write(bytes) != bytes.size() || m_file->pos() > kMostBytes) {
        m_reply->abort();
    }
}

void Engine::install(const QString& version, const QByteArray& sum)
{
    if (m_hash.result().toHex() != sum) {
        fail(Problem::Damaged, u"the checksum does not match"_s);
        return;
    }
    // Takes the old copy's place in one step; a run that uses the old one keeps it.
    m_file->setPermissions(kMayRun);
    if (!m_file->commit() || !QFile::setPermissions(program(), kMayRun)) {
        fail(Problem::Disk, m_file->errorString());
        return;
    }
    m_file.reset();
    noteVersion(version);
    m_version = version;
    m_state = State::Ready;
    qCInfo(lcEngine) << "engine" << version << "in use";
    Q_EMIT changed();
}

void Engine::noteVersion(const QString& version)
{
    QSaveFile note(m_folder + u"/version"_s);
    if (!note.open(QIODevice::WriteOnly) || note.write(version.toUtf8() + '\n') < 0 || !note.commit()) {
        qCWarning(lcEngine) << "cannot note the version:" << note.errorString();
    }
}

void Engine::fail(Problem problem, const QString& why)
{
    qCWarning(lcEngine) << "no new engine:" << why;
    m_file.reset();
    m_problem = problem;
    if (m_state != State::Ready) {
        m_state = State::Missing;
    }
    Q_EMIT changed();
}

} // namespace olivia::services
