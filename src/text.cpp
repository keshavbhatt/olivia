// SPDX-License-Identifier: MIT
#include "tk/ui/text.h"

#include "paint.h"
#include "tk/ui/buttons.h"
#include "tk/ui/icons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/progress.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QFontInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMetaMethod>
#include <QPainter>
#include <QPushButton>
#include <QTextDocument>
#include <QStyle>
#include <QStyleOption>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

QString leftToRightRun(const QString& text)
{
    // LEFT-TO-RIGHT ISOLATE ... POP DIRECTIONAL ISOLATE: drawn, never seen.
    return text.isEmpty() ? text : QChar(0x2066) + text + QChar(0x2069);
}

QString ownDirectionRun(const QString& text)
{
    // FIRST STRONG ISOLATE ... POP DIRECTIONAL ISOLATE.
    return text.isEmpty() ? text : QChar(0x2068) + text + QChar(0x2069);
}

QString plainTip(const QString& text)
{
    if (!Qt::mightBeRichText(text)) {
        return text;
    }
    return u"<p style=\"white-space:pre\">"_s + text.toHtmlEscaped() + u"</p>"_s;
}

QLabel* label(const QString& text, Role role, Tone tone, QWidget* parent)
{
    auto* l = new QLabel(parent);
    l->setTextFormat(Qt::PlainText);
    l->setText(text);
    setRole(l, role);
    if (tone != Tone::Text || role == Role::Label) {
        setTone(l, tone);
    }
    return l;
}

QLabel* sectionLabel(const QString& text, QWidget* parent)
{
    return label(text, Role::Label, Tone::Muted, parent);
}

QColor hairlineColor(const QWidget* widget)
{
    const Tokens& t = tokens();
    for (const QWidget* each = widget; each != nullptr; each = each->parentWidget()) {
        if (each->inherits("tk::ui::Sheet") || each->inherits("tk::ui::Toast")) {
            return t.borderRaised;
        }
        if (each->isWindow()) {
            const Qt::WindowType type = each->windowType();
            return type == Qt::Popup || type == Qt::ToolTip ? t.borderRaised : t.border;
        }
    }
    return t.border;
}

QFrame* hairline(QWidget* parent, bool vertical)
{
    auto* line = new QFrame(parent);
    line->setObjectName(u"hairline"_s);
    if (vertical) {
        line->setFixedWidth(1);
    } else {
        line->setFixedHeight(1);
    }
    return line;
}

// ---- ElidedLabel ----

ElidedLabel::ElidedLabel(const QString& text, QWidget* parent)
    : QLabel(parent)
{
    // Painted as written; the whole name in the tooltip too.
    setTextFormat(Qt::PlainText);
    setText(text);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
}

ElidedLabel::~ElidedLabel() = default;

QSize ElidedLabel::minimumSizeHint() const
{
    return {0, QLabel::minimumSizeHint().height()};
}

void ElidedLabel::setElideMode(Qt::TextElideMode mode)
{
    m_mode = mode;
    update();
}

bool ElidedLabel::isCut() const
{
    return shownText(contentsRect().width()) != text();
}

void ElidedLabel::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    QStyleOption option;
    option.initFrom(this);
    style()->drawPrimitive(QStyle::PE_Widget, &option, &painter, this);
    const QRect area = contentsRect();
    const QString shown = shownText(area.width());
    const QString tip = shown != text() ? plainTip(text()) : QString();
    if (toolTip() != tip) {
        setToolTip(tip);
    }
    // In its own direction: a cut Arabic name keeps its "..." at its own end.
    style()->drawItemText(&painter, area, static_cast<int>(alignment()), palette(), isEnabled(), ownDirectionRun(shown),
                          foregroundRole());
}

QString ElidedLabel::shownText(int width) const
{
    return fontMetrics().elidedText(text(), m_mode, width);
}

// ---- PathLine ----

namespace {

class PathText : public ElidedLabel
{
public:
    using ElidedLabel::ElidedLabel;

protected:
    [[nodiscard]] QString shownText(int width) const override
    {
        return PathLine::fitted(text(), fontMetrics(), width);
    }
};

} // namespace

PathLine::PathLine(const QString& path, QWidget* parent)
    : QWidget(parent)
    , m_label(new PathText({}, this))
    , m_copy(iconButton(u"copy"_s, tr("Copy path"), {}, Kind::Flat, Size::Small, this))
    , m_show(iconButton(u"folder-open"_s, tr("Show in folder"), {}, Kind::Flat, Size::Small, this))
{
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::related());
    row->addWidget(new Icon(u"folder"_s, Tone::Muted, size::icon(), this));
    setRole(m_label, Role::Small);
    setTone(m_label, Tone::Muted);
    m_label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    row->addWidget(m_label, 0);
    row->addWidget(m_copy);
    row->addWidget(m_show);
    row->addStretch(1);
    connect(m_copy, &QToolButton::clicked, this, [this] {
        QGuiApplication::clipboard()->setText(QDir::toNativeSeparators(m_path));
        Q_EMIT copied();
        showToast(window(), tr("Path copied"));
    });
    connect(m_show, &QToolButton::clicked, this, [this] {
        if (isSignalConnected(QMetaMethod::fromSignal(&PathLine::showInFolderRequested))) {
            Q_EMIT showInFolderRequested(m_path);
            return;
        }
        const QFileInfo info(m_path);
        QDesktopServices::openUrl(QUrl::fromLocalFile(info.isDir() ? info.absoluteFilePath() : info.absolutePath()));
    });
    setPath(path);
}

PathLine::~PathLine() = default;

void PathLine::setPath(const QString& path)
{
    m_path = path;
    m_label->setText(QDir::toNativeSeparators(path));
    m_label->setAccessibleName(path);
}

void PathLine::setCopyOnly(bool copyOnly)
{
    m_show->setVisible(!copyOnly);
}

QString PathLine::fitted(const QString& path, const QFontMetrics& metrics, int width)
{
    if (metrics.horizontalAdvance(path) <= width) {
        return path;
    }
    QString trimmed = path;
    while (trimmed.size() > 1 && (trimmed.endsWith(u'/') || trimmed.endsWith(u'\\'))) {
        trimmed.chop(1);
    }
    const qsizetype cut = std::max(trimmed.lastIndexOf(u'/'), trimmed.lastIndexOf(u'\\'));
    if (cut <= 0) {
        return metrics.elidedText(path, Qt::ElideMiddle, width);
    }
    const QString way = path.left(cut);
    const QString name = path.mid(cut);
    const int least = 3 * metrics.horizontalAdvance(u'm');
    const int room = width - metrics.horizontalAdvance(name);
    if (room >= least) {
        return metrics.elidedText(way, Qt::ElideRight, room) + name;
    }
    return metrics.elidedText(way, Qt::ElideRight, least) +
           metrics.elidedText(name, Qt::ElideMiddle, std::max(0, width - least));
}

// ---- Paragraph, NumberLabel ----

Paragraph::Paragraph(const QString& text, QWidget* parent)
    : QLabel(parent)
{
    setTextFormat(Qt::RichText);
    setWordWrap(true);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setParagraph(text);
}

Paragraph::~Paragraph() = default;

void Paragraph::setParagraph(const QString& text)
{
    m_text = text;
    m_rich = false;
    QString html = text.toHtmlEscaped();
    html.replace(u'\n', u"<br>"_s);
    show(html);
    setAccessibleName(text);
}

void Paragraph::setRichParagraph(const QString& html)
{
    m_text = html;
    m_rich = true;
    show(html);
    QTextDocument plain;
    plain.setHtml(html);
    setAccessibleName(plain.toPlainText());
    setTextInteractionFlags(html.contains(u"<a "_s) ? Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard
                                                   : Qt::NoTextInteraction);
}

void Paragraph::show(const QString& html)
{
    // Qt scales a line's own height; the design asks for 1.45 times the size of the type.
    const QFontMetricsF metrics(font());
    const qreal typeSize = QFontInfo(font()).pixelSize();
    const int percent = std::max(100, qRound(145.0 * typeSize / metrics.height()));
    setText(u"<p style=\"line-height:%1%; margin:0\">"_s.arg(percent) + html + u"</p>"_s);
}

void Paragraph::changeEvent(QEvent* event)
{
    // A frame measures itself anew on a style change, and drops the margins of one that has no size yet.
    const QMargins own = contentsMargins();
    QLabel::changeEvent(event);
    if (contentsMargins() != own) {
        setContentsMargins(own);
    }
    if ((event->type() == QEvent::FontChange || event->type() == QEvent::PaletteChange) && !m_text.isEmpty()) {
        if (m_rich) {
            show(m_text);
        } else {
            setParagraph(m_text);
        }
    }
}

QString inlineLink(const QString& href, const QString& text)
{
    // The colour is the palette's, so a theme switch recolours it. Underlined: in small or muted
    // text the colour alone does not tell a link from the words around it.
    return u"<a href=\"%1\" style=\"text-decoration:underline\">%2</a>"_s.arg(href.toHtmlEscaped(), text.toHtmlEscaped());
}

NumberLabel::NumberLabel(const QString& text, Role role, QWidget* parent)
    : QLabel(text, parent)
{
    setProperty("numeric", true);
    setRole(this, role);
}

NumberLabel::~NumberLabel() = default;

// ---- Badge ----

namespace {

constexpr int kDot = 7;

QFont badgeFont(BadgeKind kind)
{
    return kind == BadgeKind::Count ? numeric(ui::font(Role::Label)) : ui::font(Role::Label);
}

bool asWords(BadgeKind kind)
{
    return tokens().mood == Mood::Stage && kind != BadgeKind::Count;
}

struct BadgeColours
{
    QColor back;
    QColor fore;
};

BadgeColours badgeColours(BadgeKind kind)
{
    const Tokens& t = tokens();
    switch (kind) {
    case BadgeKind::Info:
        return {t.infoSoft, t.info};
    case BadgeKind::Success:
        return {t.successSoft, t.success};
    case BadgeKind::Warning:
        return {t.warningSoft, t.warning};
    case BadgeKind::Danger:
        return {t.dangerSoft, t.danger};
    case BadgeKind::Accent:
        return {t.accentSoft, t.accent};
    case BadgeKind::Neutral:
    case BadgeKind::Count:
        break;
    }
    return {t.fill, t.muted};
}

} // namespace

Badge::Badge(const QString& text, BadgeKind kind, QWidget* parent)
    : QWidget(parent)
    , m_text(text)
    , m_kind(kind)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAccessibleName(text);
}

Badge::~Badge() = default;

void Badge::setText(const QString& text)
{
    m_text = text;
    setAccessibleName(text);
    updateGeometry();
    update();
}

void Badge::setKind(BadgeKind kind)
{
    m_kind = kind;
    updateGeometry();
    update();
}

QSize Badge::sizeFor(const QString& text, BadgeKind kind)
{
    const QFontMetrics fm(badgeFont(kind));
    const int words = fm.horizontalAdvance(text);
    if (asWords(kind)) {
        return {kDot + scaled(6) + words, fm.height()};
    }
    const int height = scaled(22);
    if (kind == BadgeKind::Count) {
        return {std::max(height, words + (2 * scaled(6))), height};
    }
    return {words + (2 * scaled(9)), height};
}

QSize Badge::sizeHint() const
{
    return sizeFor(m_text, m_kind);
}

void Badge::paint(QPainter* painter, const QRectF& box, const QString& text, BadgeKind kind)
{
    const BadgeColours c = badgeColours(kind);
    painter->save();
    painter->setFont(badgeFont(kind));
    painter->setPen(c.fore);
    if (asWords(kind)) {
        paint::fillRounded(painter, QRectF(box.left(), box.center().y() - (kDot / 2.0), kDot, kDot), kDot / 2.0, c.fore);
        painter->drawText(box.adjusted(kDot + scaled(6), 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, text);
    } else {
        paint::fillRounded(painter, box, box.height() / 2.0, c.back);
        painter->drawText(box, Qt::AlignCenter, text);
    }
    painter->restore();
}

void Badge::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    paint(&p, QRectF(rect()), m_text, m_kind);
}

Badge* badge(const QString& text, BadgeKind kind, QWidget* parent)
{
    return new Badge(text, kind, parent);
}

// ---- Pro mark, key caps ----

namespace {

class ProMark : public QWidget
{
public:
    explicit ProMark(QWidget* parent)
        : QWidget(parent)
    {
        setObjectName(u"proMark"_s);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        setToolTip(QCoreApplication::translate("tk::ui", "Part of Pro"));
        setAccessibleName(u"Pro"_s);
    }
    [[nodiscard]] QSize sizeHint() const override { return paint::proSize(); }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        paint::proMark(&p, QRectF(rect()));
    }
};

class KeyCap : public QWidget
{
public:
    KeyCap(QString keys, QWidget* parent)
        : QWidget(parent)
        , m_keys(std::move(keys))
    {
        setObjectName(u"keyCap"_s);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        setAccessibleName(m_keys);
    }
    [[nodiscard]] QSize sizeHint() const override
    {
        const QFont f = ui::font(Role::Small);
        return {QFontMetrics(f).horizontalAdvance(m_keys) + (2 * scaled(6)), qRound(QFontInfo(f).pixelSize() * 1.6)};
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens();
        QPainter p(this);
        const QRectF box(rect());
        paint::strokeRounded(&p, box, radius::xs, t.track, 1.0);
        p.fillRect(QRectF(radius::xs - 1, box.bottom() - 2, box.width() - (2 * (radius::xs - 1)), 1), t.track);
        p.setFont(ui::font(Role::Small));
        p.setPen(t.muted);
        p.drawText(box.adjusted(0, 0, 0, -1), Qt::AlignCenter, m_keys);
    }

private:
    QString m_keys;
};

} // namespace

QWidget* proMark(QWidget* parent)
{
    return new ProMark(parent);
}

QWidget* keyCaps(const QString& keys, QWidget* parent)
{
    const QStringList alternatives = keys.split(u", "_s, Qt::SkipEmptyParts);
    if (alternatives.size() <= 1) {
        return new KeyCap(keys.trimmed(), parent);
    }
    auto* row = new QWidget(parent);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(gap::small());
    for (qsizetype i = 0; i < alternatives.size(); ++i) {
        if (i > 0) {
            layout->addWidget(label(QCoreApplication::translate("tk::ui", "or"), Role::Small, Tone::Muted, row));
        }
        layout->addWidget(new KeyCap(alternatives.at(i).trimmed(), row));
    }
    return row;
}

// ---- StatusLine ----

QString stateIcon(State state)
{
    switch (state) {
    case State::Warning:
        return u"triangle-alert"_s;
    case State::Error:
        return u"circle-alert"_s;
    case State::Success:
        return u"circle-check"_s;
    case State::Note:
    case State::Busy:
        break;
    }
    return u"info"_s;
}

Tone stateTone(State state)
{
    switch (state) {
    case State::Warning:
        return Tone::Warning;
    case State::Error:
        return Tone::Danger;
    case State::Success:
        return Tone::Success;
    case State::Note:
    case State::Busy:
        break;
    }
    return Tone::Muted;
}

StatusLine::StatusLine(State state, const QString& text, const QString& action, QWidget* parent)
    : QWidget(parent)
    , m_state(state)
    , m_text(text)
    , m_action(action)
    , m_icon(new Icon(stateIcon(state), stateTone(state), size::icon(), this))
    , m_ring(new BusyRing(false, this))
    , m_words(new QLabel(this))
{
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::related());
    setRole(m_words, Role::Small);
    m_icon->setLineOf(m_words);
    m_ring->setLineOf(m_words);
    m_ring->setTone(Tone::Muted);
    m_words->setWordWrap(true);
    m_words->setTextFormat(Qt::RichText);
    m_words->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_words->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    row->addWidget(m_icon, 0, Qt::AlignTop);
    row->addWidget(m_ring, 0, Qt::AlignTop);
    row->addWidget(m_words, 1, Qt::AlignTop);
    connect(m_words, &QLabel::linkActivated, this, &StatusLine::actionTriggered);
    m_words->installEventFilter(this);
    refresh();
}

StatusLine::~StatusLine() = default;

QWidget* StatusLine::mark() const
{
    return m_state == State::Busy ? static_cast<QWidget*>(m_ring) : m_icon;
}

void StatusLine::setIcon(const QString& icon)
{
    m_ownIcon = icon;
    refresh();
}

void StatusLine::setState(State state)
{
    m_state = state;
    refresh();
}

void StatusLine::setText(const QString& text)
{
    m_text = text;
    refresh();
}

void StatusLine::setAction(const QString& action)
{
    m_action = action;
    refresh();
}

void StatusLine::setMarkShown(bool shown)
{
    m_markShown = shown;
    refresh();
}

bool StatusLine::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_words && event->type() == QEvent::FontChange) {
        alignWords();
    }
    return QWidget::eventFilter(watched, event);
}

// In a font with low lines (Windows' own, Segoe UI) the mark is taller than a line of the words,
// which then start lower, so that the mark stays on the middle of their first line.
void StatusLine::alignWords()
{
    const int spare = m_markShown ? size::icon() - QFontMetrics(m_words->font()).height() : 0;
    const int lift = std::max(spare, 0) / 2;
    m_words->setContentsMargins(0, lift, 0, 0);
}

void StatusLine::refresh()
{
    alignWords();
    m_icon->setIcon(m_ownIcon.isEmpty() ? stateIcon(m_state) : m_ownIcon);
    m_icon->setTone(stateTone(m_state));
    m_icon->setVisible(m_markShown && m_state != State::Busy);
    m_ring->setVisible(m_markShown && m_state == State::Busy);
    setTone(m_words, stateTone(m_state));
    QString html = m_text.toHtmlEscaped();
    if (!m_action.isEmpty()) {
        html += u" <a href=\"#action\">"_s + m_action.toHtmlEscaped() + u"</a>"_s;
        m_words->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    } else {
        m_words->setTextInteractionFlags(Qt::NoTextInteraction);
    }
    m_words->setText(html);
    setAccessibleName(m_text);
}

StatusLine* statusLine(State state, const QString& text, const QString& action, QWidget* parent)
{
    return new StatusLine(state, text, action, parent);
}

// ---- NoteBox ----

NoteBox::NoteBox(State state, const QString& text, const QString& action, QWidget* parent)
    : QFrame(parent)
    , m_state(state)
    , m_icon(new Icon(stateIcon(state), stateTone(state), size::icon(), this))
    , m_words(new Paragraph(text, this))
    , m_outer(new QVBoxLayout(this))
    , m_line(new QHBoxLayout)
{
    const int room = action.isEmpty() ? 0 : 3;
    const int lift = scaled(room);
    m_outer->setContentsMargins(pad::control(), pad::row() - lift, pad::control(), pad::row() - lift);
    m_outer->setSpacing(gap::related());
    m_line->setSpacing(gap::items());
    m_icon->setLineOf(m_words, room);
    m_words->setContentsMargins(0, lift, 0, lift);
    m_words->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    m_line->addWidget(m_icon, 0, Qt::AlignTop);
    m_line->addWidget(m_words, 1, Qt::AlignTop);
    m_outer->addLayout(m_line);
    if (!action.isEmpty()) {
        m_button = button(action, Kind::Default, Size::Small, {}, this);
        m_line->addWidget(m_button, 0, Qt::AlignTop);
        connect(m_button, &QPushButton::clicked, this, &NoteBox::actionTriggered);
    }
    connect(m_words, &QLabel::linkActivated, this, &NoteBox::linkActivated);
    setAccessibleName(text);
}

void NoteBox::setText(const QString& text)
{
    m_words->setParagraph(text);
    setAccessibleName(text);
}

void NoteBox::setRichText(const QString& html)
{
    m_words->setRichParagraph(html);
    setAccessibleName(m_words->accessibleName());
}

NoteBox::~NoteBox() = default;

void NoteBox::setProgressShown(bool shown)
{
    if (shown && m_progress == nullptr) {
        m_progress = new ProgressLine({}, this);
        m_line->insertWidget(m_line->indexOf(m_words) + 1, m_progress, 1);
    }
    if (m_progress != nullptr) {
        m_progress->setVisible(shown);
    }
    m_icon->setVisible(!shown);
    m_words->setVisible(!shown);
}

void NoteBox::setDismissible(bool dismissible)
{
    if (dismissible == (m_dismiss != nullptr)) {
        return;
    }
    if (!dismissible) {
        delete m_dismiss;
        m_dismiss = nullptr;
        // Without a button on the line the words sit at the box's own padding again.
        if (m_button == nullptr) {
            m_outer->setContentsMargins(pad::control(), pad::row(), pad::control(), pad::row());
            m_words->setContentsMargins(0, 0, 0, 0);
            m_icon->setLineOf(m_words, 0);
        }
        return;
    }
    m_dismiss = iconButton(u"x"_s, tr("Dismiss"), {}, Kind::Flat, Size::Small, this);
    m_line->addWidget(m_dismiss, 0, Qt::AlignTop);
    connect(m_dismiss, &QToolButton::clicked, this, [this] {
        hide();
        Q_EMIT dismissed();
    });
    // Its own height takes the same room as a small action button's.
    if (m_button == nullptr) {
        const int lift = scaled(3);
        m_outer->setContentsMargins(pad::control(), pad::row() - lift, pad::control(), pad::row() - lift);
        m_words->setContentsMargins(0, lift, 0, lift);
        m_icon->setLineOf(m_words, 3);
    }
}

QWidget* NoteBox::mark() const
{
    return m_icon;
}

void NoteBox::arrange()
{
    if (m_button == nullptr) {
        return;
    }
    const int least = 12 * QFontInfo(m_words->font()).pixelSize();
    const int needed = (2 * pad::control()) + m_icon->sizeHint().width() + (2 * gap::items()) + least +
                       m_button->sizeHint().width() +
                       (m_dismiss != nullptr ? gap::items() + m_dismiss->sizeHint().width() : 0);
    const bool under = width() < needed;
    if (under == m_under) {
        return;
    }
    m_under = under;
    if (under) {
        m_line->removeWidget(m_button);
        m_outer->addWidget(m_button, 0, Qt::AlignRight);
    } else {
        m_outer->removeWidget(m_button);
        // Before Dismiss, which stays last on the line.
        m_line->insertWidget(m_dismiss != nullptr ? m_line->indexOf(m_dismiss) : m_line->count(), m_button, 0,
                             Qt::AlignTop);
    }
}

void NoteBox::resizeEvent(QResizeEvent* event)
{
    QFrame::resizeEvent(event);
    arrange();
}

void NoteBox::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    QPainter p(this);
    const QColor back = m_state == State::Warning   ? t.warningSoft
                        : m_state == State::Error   ? t.dangerSoft
                        : m_state == State::Success ? t.successSoft
                                                    : t.fill;
    paint::fillRounded(&p, QRectF(rect()), radius::control, back);
}

} // namespace tk::ui
