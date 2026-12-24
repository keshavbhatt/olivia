#include "services/network/proxies.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPromise>
#include <QThreadPool>
#include <QUrl>

#include <chrono>
#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

namespace {

constexpr auto kPatience = 15s;
constexpr int kSocksPort = 1080;
constexpr int kHttpPort = 8080;

QUrl service()
{
    return QUrl(u"https://music.youtube.com/generate_204"_s);
}

Proxies::Answer answerFrom(const QNetworkReply& reply)
{
    using Answer = Proxies::Answer;
    switch (reply.error()) {
    case QNetworkReply::NoError:
        return Answer::Works;
    case QNetworkReply::ProxyAuthenticationRequiredError:
        return Answer::Locked;
    case QNetworkReply::ProxyConnectionRefusedError:
    case QNetworkReply::ProxyNotFoundError:
    case QNetworkReply::ProxyConnectionClosedError:
    case QNetworkReply::ProxyTimeoutError:
    case QNetworkReply::OperationCanceledError:
        return Answer::NotThere;
    default:
        return Answer::LeadsNowhere;
    }
}

} // namespace

std::optional<QNetworkProxy> proxyFrom(const QString& address)
{
    const QString said = address.trimmed();
    const QUrl url(said.contains(u"://"_s) ? said : QString(u"http://"_s + said), QUrl::StrictMode);
    const QString kind = url.scheme().toLower();
    const bool socks = kind == "socks5"_L1 || kind == "socks5h"_L1 || kind == "socks"_L1;
    if (said.isEmpty() || !url.isValid() || url.host().isEmpty() || (!socks && kind != "http"_L1) ||
        url.path().size() > 1) {
        return std::nullopt;
    }
    return QNetworkProxy(socks ? QNetworkProxy::Socks5Proxy : QNetworkProxy::HttpProxy, url.host(),
                         static_cast<quint16>(url.port(socks ? kSocksPort : kHttpPort)),
                         url.userName(QUrl::FullyDecoded), url.password(QUrl::FullyDecoded));
}

Proxies::Proxies(QObject* parent)
    : QObject(parent)
{}

Proxies::~Proxies() = default;

void Proxies::lead(const QNetworkProxy& proxy)
{
    const QString before = door();
    if (proxy.type() == QNetworkProxy::NoProxy || !m_door.open(proxy)) {
        m_door.close();
    }
    if (door() != before) {
        Q_EMIT doorChanged();
    }
}

void Proxies::use(core::Settings::Proxy proxy, const QString& address)
{
    const int asked = ++m_asked;
    if (proxy != core::Settings::Proxy::Desktop) {
        const QNetworkProxy chosen = proxy == core::Settings::Proxy::ByHand
                                         ? proxyFrom(address).value_or(QNetworkProxy::NoProxy)
                                         : QNetworkProxy(QNetworkProxy::NoProxy);
        QNetworkProxyFactory::setUseSystemConfiguration(false);
        QNetworkProxy::setApplicationProxy(chosen);
        lead(chosen);
        return;
    }
    QNetworkProxyFactory::setUseSystemConfiguration(true);
    // A desktop may have to read its rules from the network first.
    auto promise = std::make_shared<QPromise<QNetworkProxy>>();
    promise->start();
    promise->future().then(this, [this, asked](const QNetworkProxy& first) {
        if (asked == m_asked) {
            lead(first);
        }
    });
    QThreadPool::globalInstance()->start([promise] {
        const QList<QNetworkProxy> found =
            QNetworkProxyFactory::systemProxyForQuery(QNetworkProxyQuery(service()));
        promise->addResult(found.value(0, QNetworkProxy(QNetworkProxy::NoProxy)));
        promise->finish();
    });
}

QFuture<Proxies::Answer> Proxies::test(const QString& address)
{
    const std::optional<QNetworkProxy> proxy = proxyFrom(address);
    if (!proxy) {
        return QtFuture::makeReadyValueFuture(Answer::NotThere);
    }
    // One of its own: connections that are open already go another way.
    auto* network = new QNetworkAccessManager(this);
    network->setProxy(*proxy);
    QNetworkRequest request(service());
    request.setTransferTimeout(kPatience);
    QNetworkReply* reply = network->get(request);
    auto promise = std::make_shared<QPromise<Answer>>();
    promise->start();
    connect(reply, &QNetworkReply::finished, this, [reply, network, promise] {
        promise->addResult(answerFrom(*reply));
        promise->finish();
        network->deleteLater();
    });
    return promise->future();
}

} // namespace olivia::services
