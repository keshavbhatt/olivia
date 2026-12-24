#include "ui/shell/suggestion_list.h"

#include "tk/ui/icons.h"
#include "tk/ui/style.h"

#include <QListWidget>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

enum LineKind
{
    Heading,
    Past,
    Suggested,
    Own,
    ClearPast,
};
constexpr int kKindRole = Qt::UserRole;
constexpr int kSongRole = Qt::UserRole + 1;
constexpr int kLine = 32;
constexpr int kHeading = 28;

QString iconOf(int kind)
{
    switch (kind) {
    case Past:
        return u"clock"_s;
    case ClearPast:
        return u"x"_s;
    case Own:
        return u"music"_s;
    default:
        return u"search"_s;
    }
}

class LinePainter : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& /*option*/,
                                 const QModelIndex& index) const override
    {
        return {0, tk::ui::scaled(index.data(kKindRole).toInt() == Heading ? kHeading : kLine)};
    }

    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        using namespace tk::ui;
        const Tokens& t = tokens();
        const int kind = index.data(kKindRole).toInt();
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRect box = option.rect;
        QRect words = box.adjusted(gap::items(), 0, -gap::items(), 0);
        if (kind == Heading) {
            QFont font = tk::ui::font(Role::Small);
            font.setWeight(QFont::DemiBold);
            p->setFont(font);
            p->setPen(t.muted);
        } else {
            if (option.state.testFlag(QStyle::State_Selected)) {
                p->setPen(Qt::NoPen);
                p->setBrush(t.hover);
                p->drawRoundedRect(QRectF(box), radius::control, radius::control);
            }
            const int side = size::icon();
            const QRect icon =
                QStyle::alignedRect(option.direction, Qt::AlignLeft | Qt::AlignVCenter, {side, side}, words);
            p->drawPixmap(icon.topLeft(),
                          icons::pixmap(iconOf(kind), t.muted, side, option.widget->devicePixelRatioF()));
            const int room = side + gap::items();
            words = option.direction == Qt::RightToLeft ? words.adjusted(0, 0, -room, 0)
                                                        : words.adjusted(room, 0, 0, 0);
            p->setFont(tk::ui::font(Role::Body));
            p->setPen(t.text);
        }
        const QString text =
            p->fontMetrics().elidedText(index.data().toString(), Qt::ElideRight, words.width());
        p->drawText(words, static_cast<int>(Qt::AlignVCenter | Qt::AlignLeading), text);
        p->restore();
    }
};

} // namespace

SuggestionList::SuggestionList(QWidget* window)
    : QFrame(window)
    , m_rows(new QListWidget)
{
    // Meant to lie over the page.
    setProperty("floating", true);
    setObjectName(u"suggestions"_s);
    setFocusPolicy(Qt::NoFocus);
    m_rows->setFocusPolicy(Qt::NoFocus);
    m_rows->setFrameShape(QFrame::NoFrame);
    m_rows->setMouseTracking(true);
    m_rows->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_rows->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_rows->setAccessibleName(tr("Suggestions"));
    m_rows->viewport()->setAutoFillBackground(false);
    m_rows->setItemDelegate(new LinePainter(m_rows));
    m_rows->setSpacing(0);
    auto* all = new QVBoxLayout(this);
    const int around = tk::ui::gap::small();
    all->setContentsMargins(around, around, around, around);
    all->addWidget(m_rows);
    connect(m_rows, &QListWidget::itemEntered, m_rows, [this](QListWidgetItem* item) {
        m_rows->setCurrentItem(item->flags().testFlag(Qt::ItemIsSelectable) ? item : nullptr);
    });
    connect(m_rows, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) { activate(m_rows->row(item)); });
}

SuggestionList::~SuggestionList() = default;

void SuggestionList::fill(const QStringList& past, const QStringList& suggested, const QList<core::Song>& own)
{
    m_rows->clear();
    const auto add = [this](const QString& text, LineKind kind) {
        auto* item = new QListWidgetItem(text, m_rows);
        item->setData(kKindRole, kind);
        item->setFlags(kind == Heading ? Qt::NoItemFlags : Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    };
    if (!past.isEmpty()) {
        add(tr("You searched"), Heading);
        for (const QString& words : past) {
            add(words, Past);
        }
    }
    if (!suggested.isEmpty()) {
        add(tr("Suggestions"), Heading);
        for (const QString& words : suggested) {
            add(words, Suggested);
        }
    }
    if (!own.isEmpty()) {
        add(tr("In your library"), Heading);
        for (const core::Song& song : own) {
            QStringList parts{song.title, song.artistNames()};
            parts.removeAll(QString());
            add(parts.join(u", "_s), Own);
            m_rows->item(m_rows->count() - 1)->setData(kSongRole, QVariant::fromValue(song));
        }
    }
    if (!past.isEmpty()) {
        add(tr("Clear past searches"), ClearPast);
    }
    m_rows->setCurrentRow(-1);
}

bool SuggestionList::isEmpty() const
{
    return m_rows->count() == 0;
}

void SuggestionList::step(int by)
{
    const int count = m_rows->count();
    int row = m_rows->currentRow();
    for (int tried = 0; tried < count; ++tried) {
        row = row < 0 && by < 0 ? count - 1 : (row + by + count) % count;
        if (m_rows->item(row)->flags().testFlag(Qt::ItemIsSelectable)) {
            m_rows->setCurrentRow(row);
            return;
        }
    }
}

QString SuggestionList::marked() const
{
    const QListWidgetItem* item = m_rows->currentItem();
    return item == nullptr || item->data(kKindRole).toInt() == ClearPast ? QString() : item->text();
}

bool SuggestionList::activateMarked()
{
    if (m_rows->currentRow() < 0) {
        return false;
    }
    activate(m_rows->currentRow());
    return true;
}

void SuggestionList::activate(int row)
{
    const QListWidgetItem* item = m_rows->item(row);
    if (item == nullptr || !item->flags().testFlag(Qt::ItemIsSelectable)) {
        return;
    }
    if (item->data(kKindRole).toInt() == ClearPast) {
        Q_EMIT clearPastRequested();
    } else if (item->data(kKindRole).toInt() == Own) {
        const auto song = item->data(kSongRole).value<core::Song>();
        Q_EMIT songChosen(song);
    } else {
        const QString words = item->text();
        Q_EMIT chosen(words);
    }
}

void SuggestionList::placeUnder(const QWidget* field)
{
    using tk::ui::gap::small;
    int lines = 0;
    for (int row = 0; row < m_rows->count(); ++row) {
        lines += m_rows->sizeHintForRow(row);
    }
    const QPoint at = field->mapTo(parentWidget(), QPoint(0, field->height() + small()));
    const int room = parentWidget()->height() - at.y() - small();
    setGeometry(QRect(at, QSize(field->width(), qMin(room, lines + (2 * small())))));
}

void SuggestionList::paintEvent(QPaintEvent* /*event*/)
{
    const tk::ui::Tokens& t = tk::ui::tokens();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(t.borderRaised);
    p.setBrush(t.elevated);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), tk::ui::radius::card(),
                      tk::ui::radius::card());
}

} // namespace olivia::ui
