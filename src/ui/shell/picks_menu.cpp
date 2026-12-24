#include "ui/shell/picks_menu.h"

#include "core/settings/settings.h"
#include "tk/ui/choices.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QVBoxLayout>
#include <QWidgetAction>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kWidth = 326;

} // namespace

PicksMenu::PicksMenu(core::Settings& settings, QWidget* parent)
    : QMenu(parent)
    , m_settings(settings)
    // In the order of core::Share.
    , m_share(new tk::ui::SegmentBox({tr("Familiar"), tr("Mix"), tr("New to me")}, 1, nullptr, nullptr,
                                     tk::ui::SegmentFit::Equal))
    , m_words(new tk::ui::Paragraph)
    , m_body(makeBody())
{
    setObjectName(u"picksMenu"_s);
    auto* content = new QWidgetAction(this);
    content->setDefaultWidget(m_body);
    addAction(content);
    connect(&settings, &core::Settings::picksChanged, this, &PicksMenu::showShare);
    connect(this, &QMenu::aboutToShow, this, &PicksMenu::fit);
    showShare();
}

PicksMenu::~PicksMenu() = default;

QWidget* PicksMenu::makeBody()
{
    using namespace tk::ui;
    auto* body = new QWidget;
    setTone(m_words, Tone::Muted);
    setRole(m_words, Role::Small);

    auto* goesOn = new Switch(tr("Go on with similar songs when the queue ends"));
    auto* today = new Switch(tr("Leave out songs heard today"));
    const auto follow = [this, goesOn, today] {
        goesOn->setChecked(m_settings.goesOn());
        today->setChecked(m_settings.leavesOutToday());
    };
    connect(&m_settings, &core::Settings::picksChanged, body, follow);
    follow();
    connect(goesOn, &Switch::toggled, body, [this](bool on) { m_settings.setGoesOn(on); });
    connect(today, &Switch::toggled, body, [this](bool on) { m_settings.setLeavesOutToday(on); });
    connect(m_share, &SegmentBox::currentChanged, body,
            [this](int share) { m_settings.setShare(static_cast<core::Share>(share)); });

    auto* column = new QVBoxLayout(body);
    column->setContentsMargins(gap::groups(), gap::items(), gap::groups(), gap::items());
    column->setSpacing(gap::items());
    column->addWidget(label(tr("How Olivia picks"), Role::Heading));
    column->addWidget(m_share);
    column->addWidget(m_words);
    column->addWidget(goesOn);
    column->addWidget(today);
    return body;
}

QString PicksMenu::wordsOf(core::Share share)
{
    switch (share) {
    case core::Share::Familiar:
        return tr("Songs you know first, then others like them.");
    case core::Share::New:
        return tr("Only songs you have not heard in Olivia.");
    case core::Share::Mix:
        break;
    }
    return tr("Songs you know and songs you do not, about half each.");
}

void PicksMenu::fit()
{
    // A menu does not ask how high its lines get when they wrap, and it keeps its size while the
    // choice changes: it is made for the longest words.
    const int width = tk::ui::scaled(kWidth);
    int height = 0;
    for (const core::Share share : {core::Share::Familiar, core::Share::Mix, core::Share::New}) {
        m_words->setParagraph(wordsOf(share));
        height = qMax(height, m_body->layout()->heightForWidth(width));
    }
    m_body->setFixedSize(width, height);
    showShare();
}

void PicksMenu::showShare()
{
    m_share->setCurrent(static_cast<int>(m_settings.share()));
    m_words->setParagraph(wordsOf(m_settings.share()));
}

} // namespace olivia::ui
