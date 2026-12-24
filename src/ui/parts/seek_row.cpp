#include "ui/parts/seek_row.h"

#include "services/player/player.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/seek_line.h"
#include "ui/parts/time_text.h"

#include <QHBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::ui {

using services::Player;

namespace {

constexpr int kTime = 34;

QString textOf(std::chrono::milliseconds time)
{
    return timeText(std::chrono::duration_cast<std::chrono::seconds>(time));
}

} // namespace

SeekRow::SeekRow(Player& player, QWidget* parent)
    : QWidget(parent)
    , m_player(player)
    , m_at(new tk::ui::NumberLabel(QString(), tk::ui::Role::Small))
    , m_line(new SeekLine(tr("Move in the song")))
    , m_length(new tk::ui::NumberLabel(QString(), tk::ui::Role::Small))
{
    using namespace tk::ui;
    for (NumberLabel* time : {m_at, m_length}) {
        setTone(time, Tone::Muted);
        time->setMinimumWidth(scaled(kTime));
    }
    m_length->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_line->setObjectName(u"seekLine"_s);
    m_line->setSingleStep(5000);
    m_line->setPageStep(30000);
    connect(m_line, &QSlider::sliderReleased, this,
            [this] { m_player.seek(std::chrono::milliseconds(m_line->value())); });
    connect(m_line, &QSlider::valueChanged, this, [this](int value) {
        if (m_line->isSliderDown()) {
            m_at->setText(textOf(std::chrono::milliseconds(value)));
        } else {
            m_player.seek(std::chrono::milliseconds(value));
        }
    });
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::related());
    row->addWidget(m_at);
    row->addWidget(m_line, 1);
    row->addWidget(m_length);
    connect(&player, &Player::stateChanged, this, &SeekRow::refresh);
    connect(&player, &Player::songChanged, this, &SeekRow::refresh);
    connect(&player, &Player::positionChanged, this, &SeekRow::refresh);
    connect(&player, &Player::lengthChanged, this, &SeekRow::refresh);
    connect(&player, &Player::songChanged, this, &SeekRow::markCuts);
    connect(&player, &Player::cutsChanged, this, &SeekRow::markCuts);
    markCuts();
    refresh();
}

SeekRow::~SeekRow() = default;

void SeekRow::markCuts()
{
    QList<std::pair<int, int>> marks;
    for (const services::Cut& cut : m_player.cuts()) {
        marks.append({static_cast<int>(cut.from.count()), static_cast<int>(cut.to.count())});
    }
    m_line->setMarks(marks);
}

void SeekRow::refresh()
{
    if (m_player.isLive()) {
        hide();
    } else if (parentWidget() != nullptr) {
        show();
    }
    m_line->setEnabled(!m_player.song().id.isEmpty() && m_player.state() != Player::State::Starting &&
                       m_player.state() != Player::State::Failed);
    m_length->setText(m_player.length() > 0ms ? textOf(m_player.length()) : QString());
    if (m_line->isSliderDown()) {
        return;
    }
    const QSignalBlocker quiet(m_line);
    m_line->setRange(0, std::max(1, static_cast<int>(m_player.length().count())));
    m_line->setValue(static_cast<int>(m_player.position().count()));
    m_at->setText(textOf(m_player.position()));
}

} // namespace olivia::ui
