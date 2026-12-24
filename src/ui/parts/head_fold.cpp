#include "ui/parts/head_fold.h"

#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"

#include <QEvent>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QScopedValueRollback>

#include <ranges>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr auto kWords = "foldedWords";
constexpr auto kSaves = "foldedSaves";

QString wordsOf(const QPushButton* button)
{
    return button->text().isEmpty() ? button->property(kWords).toString() : button->text();
}

void unfold(QPushButton* button)
{
    if (button->text().isEmpty()) {
        button->setText(wordsOf(button));
        button->setToolTip({});
    }
}

/// Gives how much narrower the button is now.
int fold(QPushButton* button)
{
    const int before = button->sizeHint().width();
    button->setProperty(kWords, button->text());
    button->setAccessibleName(button->text());
    button->setToolTip(tk::ui::plainTip(button->text()));
    button->setText({});
    const int saves = before - button->sizeHint().width();
    button->setProperty(kSaves, saves);
    return saves;
}

} // namespace

HeadFold::HeadFold(tk::ui::PageHead* head)
    : QObject(head)
    , m_head(head)
{
    head->installEventFilter(this);
}

HeadFold::~HeadFold() = default;

QList<QPushButton*> HeadFold::buttons() const
{
    QList<QPushButton*> found = m_head->findChildren<QPushButton*>();
    found.removeIf([this](const QPushButton* one) {
        return one->property("glyph").toString().isEmpty() || !one->isVisibleTo(m_head) ||
               wordsOf(one).isEmpty();
    });
    return found;
}

bool HeadFold::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_head && (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest ||
                              event->type() == QEvent::Show)) {
        fit();
    }
    return QObject::eventFilter(watched, event);
}

void HeadFold::fit()
{
    if (m_fitting) {
        return;
    }
    const QScopedValueRollback<bool> fitting(m_fitting, true);
    const QList<QPushButton*> all = buttons();
    if (const int high = m_head->fontMetrics().height(); high != m_fontHeight) {
        // What was saved was measured in the former size of text.
        m_fontHeight = high;
        for (QPushButton* button : all) {
            unfold(button);
        }
    }
    // The title gives way in a layout, so the head does not count it.
    const auto* title = m_head->findChild<QLabel*>(u"pageTitle"_s);
    int needs = m_head->sizeHint().width() + title->sizeHint().width();
    for (QPushButton* button : std::views::reverse(all)) {
        if (needs > m_head->width() && !button->text().isEmpty()) {
            needs -= fold(button);
        }
    }
    for (QPushButton* button : all) {
        const int more = button->property(kSaves).toInt();
        if (!button->text().isEmpty()) {
            continue;
        }
        if (needs + more > m_head->width()) {
            break;
        }
        unfold(button);
        needs += more;
    }
}

} // namespace olivia::ui
