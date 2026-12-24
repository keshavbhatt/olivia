#include "ui/parts/hero.h"

#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/cover.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

namespace olivia::ui {

Hero::Hero(services::Covers& covers, int side, QWidget* parent)
    : QWidget(parent)
    , m_cover(new Cover(covers, side))
    , m_kind(new tk::ui::ElidedLabel)
    , m_title(new tk::ui::ElidedLabel)
    , m_line(new tk::ui::ElidedLabel)
    , m_actions(new QHBoxLayout)
{
    using namespace tk::ui;
    setRole(m_kind, Role::Small);
    setTone(m_kind, Tone::Muted);
    setRole(m_title, Role::Title);
    setTone(m_line, Tone::Muted);
    m_kind->hide();
    m_actions->setSpacing(gap::related());
    m_actions->addStretch();
    auto* words = new QVBoxLayout;
    words->setSpacing(gap::related());
    words->addStretch();
    words->addWidget(m_kind);
    words->addWidget(m_title);
    words->addWidget(m_line);
    words->addLayout(m_actions);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::sections());
    row->addWidget(m_cover, 0, Qt::AlignBottom);
    row->addLayout(words, 1);
}

Hero::~Hero() = default;

void Hero::setKind(const QString& kind)
{
    m_kind->setText(kind);
    m_kind->setVisible(!kind.isEmpty());
}

void Hero::setTitle(const QString& title)
{
    m_title->setText(title);
}

void Hero::setLine(const QString& line)
{
    m_line->setText(line);
}

void Hero::addAction(QWidget* action)
{
    m_actions->insertWidget(m_actions->count() - 1, action);
}

} // namespace olivia::ui
