// Tests d'AiProposalView : lignes et mots marqués des deux côtés, correspondance des lignes
// pour le défilement, changement suivant / précédent, touches (ctrl-entrée, échap, n, p),
// marques de la note retirées à la fermeture ou quand elle change.

#include "editor/EditorTab.h"
#include "editor/Theme.h"
#include "ui/AiProposalView.h"

#include <QPushButton>
#include <QSignalSpy>
#include <QTest>

namespace {

using Sci = QsciScintillaBase;

bool hasMarker(EditorTab &editor, int line, int marker)
{
    return (editor.markersAtLine(line) & (1 << marker)) != 0;
}

// Texte couvert par l'indicateur des mots changés.
QStringList markedWords(EditorTab &editor)
{
    QStringList words;
    const auto ind = static_cast<unsigned long>(AiProposalView::WordIndicator);
    const long length = editor.SendScintilla(Sci::SCI_GETLENGTH);
    long pos = 0;
    while (pos < length) {
        const long end = editor.SendScintilla(Sci::SCI_INDICATOREND, ind, pos);
        if (editor.SendScintilla(Sci::SCI_INDICATORVALUEAT, ind, pos) != 0)
            words << editor.readRange(pos, end);
        if (end <= pos)
            break;
        pos = end;
    }
    return words;
}

const QString Original = QStringLiteral("# Titre\n\nUn éxemple de texte.\nLigne gardée.\nLigne retirée.\n");
const QString Proposal = QStringLiteral("# Titre\n\nUn exemple de texte.\nLigne gardée.\nLigne ajoutée.\nEncore une.\n");

} // namespace

class TestAiProposalView : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void marques()
    {
        const AiProposalView::Marks marks = AiProposalView::marks(Original, Proposal);
        QCOMPARE(marks.hunks.size(), 2);
        QCOMPARE(marks.removedLines, (QList<int>{2, 4}));
        QCOMPARE(marks.addedLines, (QList<int>{2, 4, 5}));
        // Mot corrigé : seul « éxemple » / « exemple » est marqué.
        QVERIFY(marks.removedWords.contains(AiProposalView::Span{2, 3, 7}));
        QVERIFY(marks.addedWords.contains(AiProposalView::Span{2, 3, 7}));
        QVERIFY(marks.removedWords.contains(AiProposalView::Span{4, 6, 7}));   // « retirée »
        QVERIFY(marks.addedWords.contains(AiProposalView::Span{4, 6, 7}));     // « ajoutée »
        // Ligne ajoutée sans vis-à-vis : pas de mots, la ligne suffit.
        for (const AiProposalView::Span &span : marks.addedWords)
            QVERIFY(span.line != 5);
    }

    void correspondanceDesLignes()
    {
        // Ligne 1 de l'original remplacée par trois lignes ; une ligne insérée après la 4.
        const QList<LineDiff::Hunk> hunks = {{1, 1, 1, 3}, {5, 0, 7, 1}};
        QCOMPARE(AiProposalView::mapLine(hunks, 0, true), 0);
        QCOMPARE(AiProposalView::mapLine(hunks, 1, true), 1);
        QCOMPARE(AiProposalView::mapLine(hunks, 2, true), 4);
        QCOMPARE(AiProposalView::mapLine(hunks, 6, true), 9);
        QCOMPARE(AiProposalView::mapLine(hunks, 3, false), 1);   // dans le bloc : borné
        QCOMPARE(AiProposalView::mapLine(hunks, 4, false), 2);
        QCOMPARE(AiProposalView::mapLine(hunks, 7, false), 5);   // ligne insérée : celle d'après
        QCOMPARE(AiProposalView::mapLine({}, 3, true), 3);
    }

    void proposition()
    {
        AiProposalView view;
        view.setTheme(Theme::byName(QStringLiteral("cahier")));
        EditorTab note;
        note.setText(Original);
        view.showPending(QStringLiteral("Rédaction"), QStringLiteral("sans modèle"));
        QVERIFY(view.statusText().contains("attente"));
        QCOMPARE(view.title(), QStringLiteral("Rédaction"));
        QVERIFY(!view.acceptButton()->isEnabled());

        view.showProposal(&note, Original, Proposal);
        QVERIFY(view.statusText().isEmpty());
        QVERIFY(view.acceptButton()->isEnabled());
        EditorTab *shown = view.proposalEditor();
        QCOMPARE(shown->text(), Proposal);
        QVERIFY(shown->isReadOnly());
        QCOMPARE(note.text(), Original);
        // Lignes : rouge dans la note, vert dans la proposition.
        QVERIFY(hasMarker(note, 2, AiProposalView::RemovedMarker));
        QVERIFY(!hasMarker(note, 3, AiProposalView::RemovedMarker));
        QVERIFY(hasMarker(note, 4, AiProposalView::RemovedMarker));
        QVERIFY(hasMarker(*shown, 5, AiProposalView::AddedMarker));
        QVERIFY(!hasMarker(*shown, 0, AiProposalView::AddedMarker));
        // Mots, en octets (UTF-8) justes.
        QCOMPARE(markedWords(note), (QStringList{"éxemple", "retirée"}));
        QCOMPARE(markedWords(*shown), (QStringList{"exemple", "ajoutée"}));

        view.clear();
        QVERIFY(!hasMarker(note, 2, AiProposalView::RemovedMarker));
        QVERIFY(markedWords(note).isEmpty());
    }

    void changementSuivant()
    {
        AiProposalView view;
        EditorTab note;
        note.setText(Original);
        view.showProposal(&note, Original, Proposal);
        int line = 0, index = 0;
        view.proposalEditor()->getCursorPosition(&line, &index);
        QCOMPARE(line, 2);   // premier changement à l'arrivée
        QVERIFY(view.goToChange(1));
        view.proposalEditor()->getCursorPosition(&line, &index);
        QCOMPARE(line, 4);
        QVERIFY(view.goToChange(1));   // en boucle
        view.proposalEditor()->getCursorPosition(&line, &index);
        QCOMPARE(line, 2);
        QVERIFY(view.goToChange(-1));
        view.proposalEditor()->getCursorPosition(&line, &index);
        QCOMPARE(line, 4);
    }

    void touches()
    {
        AiProposalView view;
        EditorTab note;
        note.setText(Original);
        view.showProposal(&note, Original, Proposal);
        QSignalSpy accepted(&view, &AiProposalView::acceptRequested);
        QSignalSpy rejected(&view, &AiProposalView::rejectRequested);
        EditorTab *shown = view.proposalEditor();
        QTest::keyClick(shown, Qt::Key_N);
        int line = 0, index = 0;
        shown->getCursorPosition(&line, &index);
        QCOMPARE(line, 4);
        QTest::keyClick(shown, Qt::Key_P);
        shown->getCursorPosition(&line, &index);
        QCOMPARE(line, 2);
        QCOMPARE(shown->text(), Proposal);   // lecture seule : rien d'écrit
        QTest::keyClick(shown, Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(accepted.count(), 1);
        QTest::keyClick(shown, Qt::Key_Escape);
        QCOMPARE(rejected.count(), 1);
        view.acceptButton()->click();
        QCOMPARE(accepted.count(), 2);
    }

    void noteModifiee()
    {
        AiProposalView view;
        EditorTab note;
        note.setText(Original);
        view.showProposal(&note, Original, Proposal);
        QSignalSpy accepted(&view, &AiProposalView::acceptRequested);
        note.append(QStringLiteral("suite\n"));
        QVERIFY(!view.acceptButton()->isEnabled());
        QVERIFY(view.statusText().contains("périmée"));
        QVERIFY(!hasMarker(note, 2, AiProposalView::RemovedMarker));
        QTest::keyClick(view.proposalEditor(), Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(accepted.count(), 0);
    }

    void erreur()
    {
        AiProposalView view;
        view.showError(QStringLiteral("IA : proposition refusée, le lien « [[x]] » a été perdu"));
        QVERIFY(view.statusText().contains("[[x]]"));
        QVERIFY(!view.acceptButton()->isEnabled());
        QVERIFY(!view.goToChange(1));
    }
};

QTEST_MAIN(TestAiProposalView)
#include "tst_aiproposalview.moc"
