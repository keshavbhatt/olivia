#include "ui/settings/proxy_choice.h"

#include "core/settings/settings.h"
#include "services/network/proxies.h"
#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Settings;
using services::Proxies;

namespace {

QString example()
{
    return u"socks5://127.0.0.1:9050"_s;
}

} // namespace

ProxyChoice::ProxyChoice(Settings& settings, Proxies& proxies)
    : m_settings(settings)
    , m_proxies(proxies)
    // In the order of Settings::Proxy.
    , m_kind(tk::ui::Field::combo(tr("Proxy"), {tr("As the desktop says"), tr("None"), tr("Set by hand")}))
    , m_byHand(new QWidget)
    , m_address(tk::ui::Field::line(tr("Address"), example()))
    , m_test(tk::ui::button(tr("Test it")))
    , m_answer(new tk::ui::StatusLine(tk::ui::State::Note, {}))
{
    using namespace tk::ui;
    m_kind->comboBox()->setObjectName(u"proxy"_s);
    m_kind->comboBox()->setCurrentIndex(static_cast<int>(settings.proxy()));
    m_address->lineEdit()->setObjectName(u"proxyAddress"_s);
    m_address->lineEdit()->setText(settings.proxyAddress());
    m_test->setObjectName(u"testProxy"_s);

    auto* across = new QHBoxLayout;
    across->setSpacing(gap::items());
    across->addWidget(m_address, 1);
    // Beside the field itself, whatever stands under it.
    auto* beside = new QVBoxLayout;
    beside->setSpacing(0);
    beside->addSpacing(m_address->labelWidget()->sizeHint().height() + gap::tight());
    beside->addWidget(m_test);
    beside->addStretch(1);
    across->addLayout(beside);
    auto* byHand = new QVBoxLayout(m_byHand);
    byHand->setContentsMargins(0, 0, 0, 0);
    byHand->setSpacing(gap::items());
    byHand->addLayout(across);
    byHand->addWidget(m_answer);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::groups());
    column->addWidget(m_kind);
    column->addWidget(m_byHand);
    m_answer->hide();

    connect(m_kind->comboBox(), &QComboBox::activated, this, [this](int kind) {
        m_settings.setProxy(static_cast<Settings::Proxy>(kind), m_settings.proxyAddress());
        showKind();
        if (m_settings.proxy() == Settings::Proxy::ByHand) {
            m_address->lineEdit()->setFocus(Qt::OtherFocusReason);
        }
    });
    connect(m_address->lineEdit(), &QLineEdit::textEdited, this, [this] {
        ++m_asked;
        m_answer->hide();
        m_address->setError({});
        m_test->setEnabled(true);
        showKind();
    });
    connect(m_address->lineEdit(), &QLineEdit::editingFinished, this, [this] { take(); });
    connect(m_test, &QPushButton::clicked, this, &ProxyChoice::test);
    showKind();
}

ProxyChoice::~ProxyChoice() = default;

void ProxyChoice::showKind()
{
    const bool byHand = m_settings.proxy() == Settings::Proxy::ByHand;
    m_byHand->setVisible(byHand);
    m_address->setHelp(byHand && m_settings.proxyAddress().isEmpty()
                           ? tr("Until there is one, Olivia uses no proxy.")
                           : QString());
}

bool ProxyChoice::take()
{
    const QString typed = m_address->lineEdit()->text().trimmed();
    if (!typed.isEmpty() && !services::proxyFrom(typed)) {
        m_address->setError(tr("Write it like %1 or http://proxy:8080.").arg(example()));
        return false;
    }
    m_address->setError({});
    m_settings.setProxy(m_settings.proxy(), typed);
    showKind();
    return !typed.isEmpty();
}

void ProxyChoice::test()
{
    if (!take()) {
        if (!m_address->hasError()) {
            m_address->setError(tr("Write an address first, like %1.").arg(example()));
        }
        m_address->lineEdit()->setFocus(Qt::OtherFocusReason);
        return;
    }
    m_test->setEnabled(false);
    m_answer->setState(tk::ui::State::Busy);
    m_answer->setText(tr("Trying it..."));
    m_answer->show();
    m_proxies.test(m_settings.proxyAddress()).then(this, [this, asked = ++m_asked](Proxies::Answer answer) {
        if (asked != m_asked) {
            return;
        }
        m_test->setEnabled(true);
        const bool works = answer == Proxies::Answer::Works;
        m_answer->setState(works ? tk::ui::State::Success : tk::ui::State::Error);
        switch (answer) {
        case Proxies::Answer::Works:
            m_answer->setText(tr("The proxy works."));
            break;
        case Proxies::Answer::NotThere:
            m_answer->setText(tr("No proxy answers at this address."));
            break;
        case Proxies::Answer::Locked:
            m_answer->setText(
                tr("The proxy wants a name and a password: socks5://name:password@address:port"));
            break;
        case Proxies::Answer::LeadsNowhere:
            m_answer->setText(tr("The proxy answers, but the music service cannot be reached through it."));
            break;
        }
    });
}

} // namespace olivia::ui
