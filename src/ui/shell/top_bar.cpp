#include "ui/shell/top_bar.h"

#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/shell/info_sheets.h"
#include "ui/shell/search_box.h"

#include <QHBoxLayout>
#include <QMenu>
#include <QToolButton>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kHeight = 64;

} // namespace

TopBar::TopBar(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_menu(new QMenu(this))
    , m_back(tk::ui::iconButton(u"arrow-left"_s, tr("Back"), QKeySequence(Qt::ALT | Qt::Key_Left)))
    , m_search(new SearchBox(music))
    , m_offline(new tk::ui::Badge(tr("Offline")))
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    QToolButton* open = tk::ui::iconButton(u"menu"_s, tr("Main menu"), mainMenuKey());
    open->setObjectName(u"mainMenuButton"_s);
    connect(open, &QToolButton::clicked, this, [this, open] { tk::ui::popUnder(m_menu, open); });

    m_back->setObjectName(u"backButton"_s);
    m_back->hide();
    connect(m_back, &QToolButton::clicked, this, &TopBar::backClicked);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(tk::ui::pad::page(), 0, tk::ui::pad::page(), 0);
    row->setSpacing(tk::ui::gap::items());
    row->addWidget(m_back);
    row->addWidget(m_search, 1);
    row->addStretch();
    row->addWidget(m_offline);
    m_offline->hide();
    row->addWidget(open);
}

TopBar::~TopBar() = default;

void TopBar::setBackShown(bool shown)
{
    m_back->setVisible(shown);
}

void TopBar::setOfflineShown(bool shown)
{
    m_offline->setVisible(shown);
}

QSize TopBar::sizeHint() const
{
    return {QWidget::sizeHint().width(), tk::ui::scaled(kHeight)};
}

} // namespace olivia::ui
