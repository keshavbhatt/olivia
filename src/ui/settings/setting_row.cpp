#include "ui/settings/setting_row.h"

#include "tk/ui/overlays.h"
#include "tk/ui/shared.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QBoxLayout>
#include <QEvent>
#include <QLabel>
#include <QPushButton>

namespace olivia::ui {

namespace {

/// The words keep this much beside the control.
constexpr int kLeastWords = 150;

} // namespace

SettingRow::SettingRow(const QString& name, const QString& note, QWidget* control)
    : m_row(new QBoxLayout(QBoxLayout::LeftToRight, this))
    , m_name(tk::ui::label(name))
    , m_note(tk::ui::label(note, tk::ui::Role::Small, tk::ui::Tone::Muted))
    , m_control(control)
{
    using namespace tk::ui;
    auto* words = new QVBoxLayout;
    words->setSpacing(0);
    for (QLabel* line : {m_name, m_note}) {
        line->setWordWrap(true);
        words->addWidget(line);
    }
    m_row->setContentsMargins(0, 0, 0, 0);
    m_row->addLayout(words, 1);
    m_row->addWidget(control, 0, Qt::AlignVCenter);
    if (control->accessibleName().isEmpty()) {
        control->setAccessibleName(name);
    }
    setNote(note);
    arrange();
}

SettingRow::~SettingRow() = default;

void SettingRow::setNote(const QString& note)
{
    m_note->setText(note);
    m_note->setHidden(note.isEmpty());
    m_control->setAccessibleDescription(note);
}

void SettingRow::arrange()
{
    using namespace tk::ui;
    const bool beside = width() >= m_control->sizeHint().width() + gap::groups() + scaled(kLeastWords);
    m_row->setDirection(beside ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    m_row->setAlignment(m_control, beside ? Qt::AlignVCenter : Qt::AlignLeading);
    m_row->setSpacing(beside ? gap::groups() : gap::related());
}

void SettingRow::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    arrange();
}

bool SettingRow::event(QEvent* event)
{
    if (event->type() == QEvent::LayoutRequest) {
        arrange();
    }
    return QWidget::event(event);
}

tk::ui::SettingsSection* onlySection(tk::ui::SettingsPage& page, const QString& name)
{
    tk::ui::SettingsSection* section = page.addSection(name);
    section->layout()->itemAt(0)->widget()->hide();
    section->layout()->setSpacing(tk::ui::gap::groups());
    return section;
}

void askOver(tk::ui::Sheet* sheet, const QString& question, const QString& detail, const QString& action,
             const std::function<void()>& onYes)
{
    auto* ask = new tk::ui::Sheet(question);
    ask->setObjectName(QStringLiteral("question"));
    ask->body()->addWidget(new tk::ui::Paragraph(detail));
    const tk::ui::FootButtons foot = ask->setFoot(action, tk::ui::Kind::Destructive);
    QObject::connect(foot.primary, &QPushButton::clicked, ask, [ask, onYes] {
        onYes();
        ask->finish(true);
    });
    ask->openOver(sheet);
}

} // namespace olivia::ui
