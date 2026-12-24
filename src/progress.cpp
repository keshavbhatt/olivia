// SPDX-License-Identifier: MIT
#include "tk/ui/progress.h"

#include "internal.h"
#include "paint.h"
#include "tk/ui/text.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QEvent>
#include <QHBoxLayout>
#include <QResizeEvent>
#include <QLabel>
#include <QPainter>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

constexpr int kFrameMs = 16;
constexpr int kPassMs = 1400;
constexpr int kTrackHeight = 4;
constexpr int kSweepMs = 2600;

} // namespace

BusyRing::BusyRing(bool large, QWidget* parent)
    : QWidget(parent)
    , m_timer(new QTimer(this))
    , m_large(large)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_timer->setInterval(kFrameMs);
    connect(m_timer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
}

BusyRing::~BusyRing() = default;

void BusyRing::setTone(Tone tone)
{
    m_tone = tone;
    update();
}

void BusyRing::setLineHeight(int height)
{
    m_line = height / textScale();
    m_words = nullptr;
    updateGeometry();
}

void BusyRing::setLineOf(const QWidget* words)
{
    m_words = words;
    const_cast<QWidget*>(words)->installEventFilter(this);
    updateGeometry();
}

bool BusyRing::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_words && event->type() == QEvent::FontChange) {
        updateGeometry();
    }
    return false;
}

QSize BusyRing::sizeHint() const
{
    const int side = m_large ? size::iconLarge() : size::icon();
    const QWidget* words = m_words;
    const int line = words != nullptr ? QFontMetrics(words->font()).height() : qRound(m_line * textScale());
    return {side, std::max(side, line)};
}

void BusyRing::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (!internal::isWaitStill()) {
        m_timer->start();
    }
}

void BusyRing::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    m_timer->stop();
}

void BusyRing::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    const int side = m_large ? size::iconLarge() : size::icon();
    const QRectF box((width() - side) / 2.0, (height() - side) / 2.0, side, side);
    paint::busyRing(&p, box, color(m_tone, this), m_large ? 3.0 : 2.0, paint::ringAngle());
}

QWidget* busyLine(const QString& text, bool centered, QWidget* parent)
{
    auto* line = new QWidget(parent);
    auto* ring = new BusyRing(centered, line);
    auto* words = label(text, Role::Body, Tone::Muted, line);
    words->setObjectName(u"busyWords"_s);
    if (centered) {
        auto* column = new QVBoxLayout(line);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(gap::items());
        column->addWidget(ring, 0, Qt::AlignHCenter);
        words->setAlignment(Qt::AlignHCenter);
        words->setWordWrap(true);
        column->addWidget(words);
    } else {
        auto* row = new QHBoxLayout(line);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(gap::related());
        row->addWidget(ring);
        row->addWidget(words, 1);
    }
    return line;
}

namespace {

class Track : public QWidget
{
public:
    explicit Track(ProgressLine* owner)
        : QWidget(owner)
        , m_owner(owner)
    {
        setFixedHeight(kTrackHeight);
        setProperty("kFixed", true);
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens(this);
        QPainter p(this);
        const QRectF whole(rect());
        paint::fillRounded(&p, whole, 2, t.track);
        const qreal fraction = m_owner->fraction();
        if (fraction >= 0) {
            if (fraction > 0) {
                paint::fillRounded(&p, QRectF(0, 0, whole.width() * std::min(fraction, 1.0), whole.height()), 2,
                                   t.accentStrong);
            }
            if (m_owner->hasSweep() && fraction < 1.0 && !internal::isStill()) {
                const qreal band = whole.width() * 0.22;
                const qreal pass = static_cast<qreal>(QDateTime::currentMSecsSinceEpoch() % kSweepMs) / kSweepMs;
                QColor soft = t.accentStrong;
                soft.setAlphaF(0.38F);
                p.setClipRect(whole);
                paint::fillRounded(&p, QRectF((pass * (whole.width() + band)) - band, 0, band, whole.height()), 2, soft);
            }
            return;
        }
        const qreal piece = whole.width() * 0.35;
        qreal x = whole.width() * 0.30;
        if (!internal::isWaitStill()) {
            const qreal pass = static_cast<qreal>(QDateTime::currentMSecsSinceEpoch() % kPassMs) / kPassMs;
            x = (pass * (whole.width() + piece)) - piece;
        }
        p.setClipRect(whole);
        paint::fillRounded(&p, QRectF(x, 0, piece, whole.height()), 2, t.accentStrong);
    }

private:
    ProgressLine* m_owner;
};

} // namespace

ProgressLine::ProgressLine(const QString& words, QWidget* parent)
    : QWidget(parent)
    , m_ring(new BusyRing(false, this))
    , m_words(label(words, Role::Body, Tone::Text, this))
    , m_count(new NumberLabel({}, Role::Body, this))
    , m_track(new Track(this))
    , m_timer(new QTimer(this))
{
    setTone(m_count, Tone::Muted);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::related());
    auto* row = new QHBoxLayout;
    row->setSpacing(gap::items());
    m_words->setWordWrap(true);
    m_ring->setLineOf(m_words);
    m_ring->hide();
    auto* named = new QHBoxLayout;
    named->setSpacing(gap::related());
    named->addWidget(m_ring, 0, Qt::AlignTop);
    named->addWidget(m_words, 1);
    row->addLayout(named, 1);
    row->addWidget(m_count, 0, Qt::AlignBottom);
    m_row = row;
    m_under = new QHBoxLayout;
    m_under->setContentsMargins(0, 0, 0, 0);
    column->addLayout(row);
    column->addLayout(m_under);
    column->addWidget(m_track);
    m_timer->setInterval(kFrameMs);
    connect(m_timer, &QTimer::timeout, m_track, qOverload<>(&QWidget::update));
    setAccessibleName(words);
}

ProgressLine::~ProgressLine() = default;

void ProgressLine::setWords(const QString& words)
{
    m_words->setText(words);
    setAccessibleName(words);
    arrange();
}

void ProgressLine::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    arrange();
}

void ProgressLine::arrange()
{
    if (m_row == nullptr || m_under == nullptr) {
        return;
    }
    const int ring = m_ring->isVisibleTo(this) ? m_ring->sizeHint().width() + gap::related() : 0;
    const int words = m_words->fontMetrics().horizontalAdvance(m_words->text());
    const int count = m_count->text().isEmpty() ? 0 : gap::items() + m_count->sizeHint().width();
    const bool under = width() > 0 && ring + words + count > width();
    if (under == m_countUnder) {
        return;
    }
    m_countUnder = under;
    (under ? m_row : m_under)->removeWidget(m_count);
    if (under) {
        m_under->setContentsMargins(ring, 0, 0, 0);
        m_under->addWidget(m_count, 0, Qt::AlignLeft);
    } else {
        m_row->addWidget(m_count, 0, Qt::AlignBottom);
    }
}

QString ProgressLine::words() const
{
    return m_words->text();
}

void ProgressLine::setCount(const QString& count)
{
    m_countText = count;
    showCount();
}

void ProgressLine::setRate(const QString& rate)
{
    m_rate = rate;
    showCount();
}

void ProgressLine::showCount()
{
    QString both = m_countText;
    if (!m_rate.isEmpty()) {
        both += both.isEmpty() ? m_rate : u" \u00B7 "_s + m_rate;
    }
    m_count->setText(both);
    setAccessibleDescription(both);
    arrange();
}

void ProgressLine::setRing(bool shown)
{
    m_ring->setVisible(shown);
    arrange();
}

void ProgressLine::setSweep(bool sweep)
{
    m_sweep = sweep;
    run();
}

void ProgressLine::setFraction(qreal fraction)
{
    m_fraction = fraction;
    run();
}

void ProgressLine::run()
{
    // A line with no amount says that work goes on, and moves as a busy ring does; the shine
    // over one with an amount is only ornament.
    const bool moves = m_fraction < 0 ? !internal::isWaitStill() : m_sweep && m_fraction < 1.0 && !internal::isStill();
    if (moves) {
        m_timer->start();
    } else {
        m_timer->stop();
    }
    m_track->update();
}

void ProgressLine::paintEvent(QPaintEvent* /*event*/) {}

QString aboutDuration(qint64 seconds, bool startsSentence)
{
    constexpr qint64 kMinute = 60;
    constexpr qint64 kHour = 60 * kMinute;
    constexpr qint64 kDay = 24 * kHour;
    const auto say = [](const char* text, qint64 n = -1) {
        return QCoreApplication::translate("tk::ui", text, nullptr, static_cast<int>(n));
    };
    QString words;
    if (seconds < 10) {
        words = say("a few seconds");
    } else if (seconds < 55) {
        words = say("about %n seconds", ((seconds + 5) / 10) * 10);
    } else if (seconds < 90) {
        words = say("about a minute");
    } else if (seconds < 10 * kMinute) {
        words = say("about %n minutes", (seconds + (kMinute / 2)) / kMinute);
    } else if (seconds < 55 * kMinute) {
        words = say("about %n minutes", ((seconds + (150)) / (5 * kMinute)) * 5);
    } else if (seconds < 90 * kMinute) {
        words = say("about an hour");
    } else if (seconds < 22 * kHour) {
        words = say("about %n hours", (seconds + (kHour / 2)) / kHour);
    } else if (seconds < 36 * kHour) {
        words = say("about a day");
    } else {
        words = say("about %n days", (seconds + (kDay / 2)) / kDay);
    }
    if (startsSentence && !words.isEmpty()) {
        words[0] = words.at(0).toUpper();
    }
    return words;
}

} // namespace tk::ui
