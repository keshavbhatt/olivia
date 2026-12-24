#include "ui/shell/player_bar.h"

#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kHeight = 88;
constexpr int kArt = 56;

} // namespace

PlayerBar::PlayerBar(QWidget* parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    auto* words = new QVBoxLayout;
    words->setSpacing(tk::ui::gap::tight());
    words->addStretch();
    words->addWidget(tk::ui::label(tr("Nothing is playing"), tk::ui::Role::BodyStrong));
    words->addWidget(tk::ui::label(tr("Click a song. Olivia goes on from there."), tk::ui::Role::Small,
                                   tk::ui::Tone::Muted));
    words->addStretch();

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(tk::ui::pad::card(), 0, tk::ui::pad::card(), 0);
    row->setSpacing(tk::ui::gap::items());
    row->addWidget(new tk::ui::IconTile(u"music"_s, kArt));
    row->addLayout(words, 1);
}

PlayerBar::~PlayerBar() = default;

QSize PlayerBar::sizeHint() const
{
    return {QWidget::sizeHint().width(), tk::ui::scaled(kHeight)};
}

void PlayerBar::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.fillRect(rect(), tk::ui::tokens().bar);
}

} // namespace olivia::ui
