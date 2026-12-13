// Tests de ToolTip : texte venu du projet (balises, entités, retours à la ligne) affiché
// tel quel, jamais interprété comme du HTML.

#include "ui/ToolTip.h"

#include <QTest>
#include <QTextDocument>

class TestToolTip : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void texteBrut()
    {
        QVERIFY(ToolTip::plain(QString()).isEmpty());
        for (const QString &text : {QStringLiteral("Branche <img src='file:///etc/x.png'>"),
                                    QStringLiteral("<a href='x'>lien</a> &amp; &lt;"),
                                    QStringLiteral("ligne 1\nligne 2"), QStringLiteral("simple")}) {
            const QString tip = ToolTip::plain(text);
            QVERIFY(Qt::mightBeRichText(tip));   // forcé en HTML, donc jamais deviné
            QTextDocument doc;
            doc.setHtml(tip);
            QCOMPARE(doc.toPlainText(), text);
        }
    }
};

QTEST_MAIN(TestToolTip)
#include "tst_tooltip.moc"
