// Tests de CodeFont : police par défaut, variante sans ligatures, interligne.

#include "editor/CodeFont.h"

#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetrics>
#include <QTest>

class TestCodeFont : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void choix()
    {
        const bool jetBrains = QFontDatabase::hasFamily(QStringLiteral("JetBrains Mono"));
        const QString byDefault = jetBrains ? QStringLiteral("JetBrains Mono")
                                            : QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
        QCOMPARE(CodeFont::font().family(), byDefault);
        // Un réglage l'emporte toujours.
        const QFont chosen = CodeFont::font(QStringLiteral("DejaVu Sans Mono"), 14);
        QCOMPARE(chosen.family(), QStringLiteral("DejaVu Sans Mono"));
        QCOMPARE(chosen.pointSize(), 14);
        QCOMPARE(CodeFont::withoutLigatures(chosen), chosen);
        if (jetBrains)
            QCOMPARE(CodeFont::withoutLigatures(CodeFont::font()).family(), QStringLiteral("JetBrains Mono NL"));
    }

    // Même hauteur de ligne avec toutes les polices qui ne la dépassent pas déjà.
    void interligne()
    {
        for (const QString &family : QFontDatabase::families()) {
            const QFont font = CodeFont::font(family, 11);
            const int extra = CodeFont::extraLineSpacing(font);
            QVERIFY(extra >= 0);
            if (extra > 0)
                QCOMPARE(QFontMetrics(font).height() + extra, qRound(QFontInfo(font).pixelSize() * 1.43));
        }
    }
};

QTEST_MAIN(TestCodeFont)
#include "tst_codefont.moc"
