#include "ui/pages/recap_page.h"

#include "services/covers/covers.h"
#include "services/library/library.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/fields.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/head_fold.h"
#include "ui/parts/motion.h"
#include "ui/parts/recap_view.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Span;

namespace {

constexpr int kPeriodWidth = 184;
constexpr int kPictureWidth = 900;
/// Sharp on any screen it is sent to.
constexpr double kPictureScale = 2;
constexpr std::chrono::seconds kLongestWait{5};

} // namespace

RecapPage::RecapPage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_head(new tk::ui::PageHead(tr("Recap")))
    , m_span(new tk::ui::SegmentBox({tr("Month"), tr("Year")}, 0))
    , m_period(new QComboBox)
    , m_save(
          tk::ui::button(tr("Save as a picture"), tk::ui::Kind::Default, tk::ui::Size::Default, u"image"_s))
    , m_column(new QVBoxLayout(this))
{
    using namespace tk::ui;
    setObjectName(u"recapPage"_s);
    m_period->setObjectName(u"recapPeriod"_s);
    m_period->setAccessibleName(tr("Month or year"));
    styleComboPopup(m_period);
    const auto fit = [this] { m_period->setFixedWidth(scaled(kPeriodWidth)); };
    connect(notifier(), &StyleNotifier::scaleChanged, m_period, fit);
    fit();
    m_save->setObjectName(u"saveRecap"_s);
    m_head->addAction(m_span);
    m_head->addAction(m_period);
    m_head->addAction(m_save);
    new HeadFold(m_head);
    auto* head = new QHBoxLayout;
    head->setContentsMargins(pad::page(), 0, pad::page(), 0);
    head->addWidget(m_head);
    m_column->setContentsMargins(0, gap::tight(), 0, 0);
    m_column->setSpacing(gap::groups());
    m_column->addLayout(head);

    connect(m_span->group(), &QButtonGroup::idToggled, this, [this](int /*id*/, bool on) {
        if (on) {
            fillPeriods();
            showPeriod();
        }
    });
    connect(m_period, &QComboBox::activated, this, &RecapPage::showPeriod);
    connect(m_save, &QPushButton::clicked, this, &RecapPage::askForPicture);
    connect(&music.library, &services::Library::played, this, [this] {
        // While it is looked at, it stays as it is.
        m_stale = true;
    });
}

RecapPage::~RecapPage() = default;

void RecapPage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_stale) {
        refresh();
    }
}

Span RecapPage::span() const
{
    return m_span->current() == 0 ? Span::Month : Span::Year;
}

void RecapPage::refresh()
{
    m_stale = false;
    const bool enough = m_music.library.songsHeardCount() >= kFewest;
    for (QWidget* part :
         {static_cast<QWidget*>(m_span), static_cast<QWidget*>(m_period), static_cast<QWidget*>(m_save)}) {
        part->setVisible(enough);
    }
    if (!enough) {
        showBody(scrolled(new tk::ui::EmptyState(
            u"chart-column"_s, tr("Your first recap is on its way"),
            tr("Listen for a few days, and Olivia shows your top songs and artists here. It is counted on "
               "this computer only."))));
        return;
    }
    fillPeriods();
    showPeriod();
}

void RecapPage::fillPeriods()
{
    const QDate before = m_period->currentData().toDate();
    m_period->clear();
    const QList<QDate> months = m_music.library.monthsHeard();
    for (const QDate month : months) {
        if (span() == Span::Month) {
            m_period->addItem(QLocale().toString(month, u"MMMM yyyy"_s), month);
        } else if (const QDate year(month.year(), 1, 1); m_period->findData(year) < 0) {
            m_period->addItem(QString::number(month.year()), year);
        }
    }
    m_period->setCurrentIndex(std::max(0, m_period->findData(before)));
}

QString RecapPage::periodName() const
{
    return m_period->currentText();
}

void RecapPage::showPeriod()
{
    const QDate first = m_period->currentData().toDate();
    const QDateTime from = first.startOfDay();
    const QDateTime until = (span() == Span::Month ? first.addMonths(1) : first.addYears(1)).startOfDay();
    const services::Library& library = m_music.library;
    m_recap = core::recapOf(library.heard(from, until), library.songsHeard(from, until), span());
    auto* page = new QWidget;
    QVBoxLayout* column = pageColumn(page);
    addInLine(column, new RecapView(m_music, m_recap, span(), periodName(), RecapView::For::Page));
    column->addStretch();
    showBody(scrolled(page, column));
}

void RecapPage::showBody(QWidget* body)
{
    fadeOver(this, Pace::Quick);
    if (m_body != nullptr) {
        m_body->hide();
        m_body->deleteLater();
    }
    m_body = body;
    m_column->addWidget(body, 1);
}

void RecapPage::askForPicture()
{
    const QString name = u"olivia-"_s + periodName().toLower().replace(u' ', u'-') + u".png"_s;
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const QString file = QFileDialog::getSaveFileName(this, tr("Save as a picture"),
                                                      QDir(folder).filePath(name), tr("Picture (*.png)"));
    if (file.isEmpty()) {
        return;
    }
    const QString problem = savePicture(file);
    if (problem.isEmpty()) {
        const QFileInfo saved(file);
        tk::ui::showToast(window(), tr("Saved as %1 in %2").arg(saved.fileName(), saved.dir().dirName()));
    } else {
        tk::ui::showToast(window(), tr("The picture could not be saved: %1").arg(problem), {}, {},
                          tk::ui::State::Error);
    }
}

QString RecapPage::savePicture(const QString& file) const
{
    RecapView view(m_music, m_recap, span(), periodName(), RecapView::For::Picture);
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.setFixedWidth(tk::ui::scaled(kPictureWidth));
    view.show();
    view.adjustSize();
    // Covers in a size that was not shown before are still on their way.
    if (m_music.covers.isFetching()) {
        QEventLoop waiting;
        connect(&m_music.covers, &services::Covers::fetched, &waiting, &QEventLoop::quit);
        QTimer::singleShot(kLongestWait, &waiting, &QEventLoop::quit);
        waiting.exec(QEventLoop::ExcludeUserInputEvents);
    }
    QImage picture(view.size() * kPictureScale, QImage::Format_RGB32);
    picture.setDevicePixelRatio(kPictureScale);
    picture.fill(tk::ui::tokens().bg);
    QPainter painter(&picture);
    view.render(&painter, {}, {}, QWidget::DrawChildren);
    painter.end();
    QSaveFile out(file);
    return out.open(QIODevice::WriteOnly) && picture.save(&out, "PNG") && out.commit() ? QString()
                                                                                       : out.errorString();
}

} // namespace olivia::ui
