#include <QFile>
#include <QRegularExpression>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {

QString read(const char* path)
{
    QFile file(QString::fromUtf8(path));
    return file.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(file.readAll()) : QString();
}

/// Text for users keeps to what changed for them, in plain punctuation.
QString forbiddenIn(const QString& text)
{
    static const QRegularExpression kForbidden(
        u"[\\x{2013}\\x{2014}]|licen[cs]\\w*|\\baccounts?\\b|checkout|evaluation|\\btrials?\\b|supporters?|"
        u"\\bpro\\b|activat\\w*|purchase|subscription"_s,
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    return kForbidden.match(text).captured(0);
}

} // namespace

class ChangelogTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void hasThisVersion()
    {
        const QRegularExpression heading(u"^## \\["_s +
                                             QRegularExpression::escape(QStringLiteral(OLIVIA_VERSION)) +
                                             u"\\] - (\\d{4}-\\d{2}-\\d{2}|unreleased)$"_s,
                                         QRegularExpression::MultilineOption);
        QVERIFY(heading.match(read(OLIVIA_CHANGELOG_PATH)).hasMatch());
    }

    void speaksToUsers()
    {
        QCOMPARE(forbiddenIn(read(OLIVIA_CHANGELOG_PATH)), QString());
        // The README names the program's licence in its last section only.
        QString readme = read(OLIVIA_README_PATH);
        QVERIFY(!readme.isEmpty());
        readme.remove(QRegularExpression(u"^## Licence[\\s\\S]*"_s, QRegularExpression::MultilineOption));
        QCOMPARE(forbiddenIn(readme), QString());
    }
};

QTEST_GUILESS_MAIN(ChangelogTest)
#include "tst_changelog.moc"
