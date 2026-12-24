#include "ui/shell/top_bar.h"

#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "ui/shell/info_sheets.h"

#include <QHBoxLayout>
#include <QMenu>
#include <QPainter>
#include <QToolButton>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kHeight = 64;

} // namespace

TopBar::TopBar(QWidget* parent)
    : QWidget(parent)
    , m_menu(new QMenu(this))
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    QToolButton* open = tk::ui::iconButton(u"menu"_s, tr("Main menu"), mainMenuKey());
    open->setObjectName(u"mainMenuButton"_s);
    connect(open, &QToolButton::clicked, this, [this, open] { tk::ui::popUnder(m_menu, open); });

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(tk::ui::pad::page(), 0, tk::ui::pad::page(), 0);
    row->setSpacing(tk::ui::gap::items());
    row->addStretch();
    row->addWidget(open);
}

TopBar::~TopBar() = default;

QSize TopBar::sizeHint() const
{
    return {QWidget::sizeHint().width(), tk::ui::scaled(kHeight)};
}

void TopBar::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.fillRect(rect(), tk::ui::tokens().bg);
}

} // namespace olivia::ui
