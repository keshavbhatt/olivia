// SPDX-License-Identifier: MIT
#include "gallery.h"

#include "layouts.h"
#include "sections.h"
#include "tk/ui/ui.h"

#include <QApplication>
#include <QComboBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace tk::ui;

namespace gallery {

namespace {

// The page behind the specimens: a shade off the page colour, so each stage shows.
class Backdrop : public QWidget
{
public:
    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        p.fillRect(rect(), mix(tokens().bg, tokens().text, 0.06));
    }
};

class BarBack : public QWidget
{
public:
    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        p.fillRect(rect(), tokens().bar);
        p.fillRect(QRect(0, height() - 1, width(), 1), tokens().border);
    }
};

} // namespace

const QList<BrandChoice>& brands()
{
    static const QList<BrandChoice> all = {
        {u"invoicedesk"_s, u"Invoice Desk"_s, {QColor(0x0F7F5F), QColor(0x3FC28F), {}}},
        {u"pdfsumo"_s, u"PDF Sumo"_s, {QColor(0xD32F2F), QColor(0xFF6B66), {}}},
        {u"omnidict"_s, u"Omnidict"_s, {QColor(0x1C71D8), QColor(0x62A0EA), {}}},
        {u"resumedesk"_s, u"Resume Desk"_s, {QColor(0x0B6E63), QColor(0x4FD1C1), {}}},
        {u"nightflap"_s, u"Nightflap"_s, {QColor(0xB86E12), QColor(0xE9A13B), {}}},
        {u"paraphrase"_s, u"Paraphrase"_s, {QColor(0x2747C9), QColor(0x9DB0FF), {}}},
    };
    return all;
}

Gallery::Gallery(QWidget* parent)
    : QWidget(parent)
    , m_column(new QVBoxLayout(this))
    , m_scroll(new QScrollArea(this))
{
    setWindowTitle(titleWithApp(u"Every part in every state"_s));
    m_column->setContentsMargins(0, 0, 0, 0);
    m_column->setSpacing(0);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_column->addWidget(m_scroll, 1);
    rebuild();
}

Gallery::~Gallery() = default;

QWidget* Gallery::buildBar()
{
    auto* bar = new BarBack(this);
    bar->setObjectName(u"galleryBar"_s);
    auto* flow = new FlowLayout(bar);
    flow->setContentsMargins(pad::page(), gap::related(), pad::page(), gap::related());
    const auto group = [bar, flow](const QString& name, QWidget* control) {
        auto* holder = new QWidget(bar);
        auto* row = new QHBoxLayout(holder);
        row->setContentsMargins(0, 0, gap::items(), 0);
        row->setSpacing(gap::related());
        row->addWidget(label(name, Role::Small, Tone::Muted, holder));
        row->addWidget(control);
        flow->addWidget(holder);
    };

    auto* themes = new SegmentBox({u"System"_s, u"Light"_s, u"Dark"_s}, static_cast<int>(theme()), nullptr, bar);
    themes->setSmall(true);
    themes->setAccessibleName(u"Theme"_s);
    connect(themes, &SegmentBox::currentChanged, this, [](int index) { setTheme(static_cast<Theme>(index)); });
    connect(notifier(), &StyleNotifier::changed, themes, [themes] { themes->setCurrent(static_cast<int>(theme())); });
    group(u"Theme"_s, themes);

    auto* mood = new SegmentBox({u"Refined"_s, u"Stage"_s}, config().mood == Mood::Stage ? 1 : 0, nullptr, bar);
    mood->setSmall(true);
    mood->setAccessibleName(u"Mood"_s);
    connect(mood, &SegmentBox::currentChanged, this, [this](int index) {
        Config next = config();
        next.mood = index == 1 ? Mood::Stage : Mood::Refined;
        setConfig(next);
        QMetaObject::invokeMethod(this, &Gallery::rebuild, Qt::QueuedConnection);
    });
    group(u"Mood"_s, mood);

    auto* colour = new QComboBox(bar);
    colour->setAccessibleName(u"App colour"_s);
    colour->setToolTip(u"App colour"_s);
    int current = 0;
    for (const BrandChoice& choice : brands()) {
        colour->addItem(choice.name);
        if (choice.brand.brand == config().brand.brand) {
            current = colour->count() - 1;
        }
    }
    colour->setCurrentIndex(current);
    styleComboPopup(colour);
    connect(colour, &QComboBox::currentIndexChanged, this, [](int index) {
        Config next = config();
        next.brand = brands().at(index).brand;
        setConfig(next);
    });
    group(u"App colour"_s, colour);

    QStringList sizes;
    for (const qreal size : textSizeChoices()) {
        sizes << u"%1%"_s.arg(qRound(size * 100.0));
    }
    auto* text = new SegmentBox(sizes, static_cast<int>(textSizeChoices().indexOf(textSize())), nullptr, bar);
    text->setSmall(true);
    text->setAccessibleName(u"Size of text and controls"_s);
    text->setToolTip(u"Size of text and controls: 100% follows the desktop"_s);
    connect(text, &SegmentBox::currentChanged, this, [](int index) { setTextSize(textSizeChoices().at(index)); },
            Qt::QueuedConnection);
    connect(notifier(), &StyleNotifier::scaleChanged, text,
            [text] { text->setCurrent(static_cast<int>(textSizeChoices().indexOf(textSize()))); });
    group(u"Text"_s, text);

    QPushButton* narrow = button(u"1024 by 640"_s, Kind::Default, Size::Small, {}, bar);
    narrow->setToolTip(u"Resize the window to the smallest size an app must work at"_s);
    connect(narrow, &QPushButton::clicked, this, [this] { resize(1024, 640); });
    flow->addWidget(narrow);
    return bar;
}

void Gallery::rebuild()
{
    if (m_rebuilding) {
        return;
    }
    m_rebuilding = true;
    const int at = m_scroll->verticalScrollBar()->value();
    delete m_bar;
    m_bar = buildBar();
    m_column->insertWidget(0, m_bar);

    auto* page = new Backdrop;
    auto* body = new QVBoxLayout(page);
    body->setContentsMargins(pad::page(), pad::page(), pad::page(), pad::page());
    body->setSpacing(gap::sections() + gap::items());
    m_sections.clear();
    auto* head = new PageHead(u"Every part in every state"_s, page);
    head->setSubtitle(u"States are frozen here so they can be compared; hover and the keyboard still work."_s);
    body->addWidget(head);
    const QList<Section> sections = buildSections(page);
    for (const Section& section : sections) {
        auto* holder = new QWidget(page);
        holder->setObjectName(u"section-"_s + section.id);
        auto* box = new QVBoxLayout(holder);
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(gap::related());
        box->addWidget(label(section.title, Role::Heading, Tone::Text, holder));
        auto* why = new Paragraph(section.why, holder);
        setTone(why, Tone::Muted);
        box->addWidget(why);
        box->addSpacing(gap::small());
        box->addWidget(section.body);
        body->addWidget(holder);
        m_sections.append({section.id, holder});
    }
    body->addStretch(1);
    m_content = page;
    m_scroll->setWidget(page);
    m_scroll->verticalScrollBar()->setValue(at);
    m_rebuilding = false;
}

void Gallery::growToContent()
{
    const int width = m_scroll->viewport()->width();
    const int content = m_content->layout()->totalHeightForWidth(width);
    resize(this->width(), m_bar->height() + content);
}

bool Gallery::grab(const QString& path, bool sections)
{
    bool ok = QWidget::grab().save(path);
    if (sections) {
        const QFileInfo info(path);
        const QString base = info.path() + u'/' + info.completeBaseName();
        for (const auto& [id, holder] : std::as_const(m_sections)) {
            const QRect box(holder->mapTo(this, QPoint(0, 0)), holder->size());
            ok = QWidget::grab(box.adjusted(-8, -8, 8, 8).intersected(rect())).save(base + u'-' + id + u".png"_s) && ok;
        }
    }
    return ok;
}

void Gallery::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.fillRect(rect(), mix(tokens().bg, tokens().text, 0.06));
}

} // namespace gallery
