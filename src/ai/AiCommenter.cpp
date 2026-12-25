#include "ai/AiCommenter.h"

#include "config/Language.h"
#include "ai/AiClient.h"
#include "editor/EditorTab.h"

#include <QJsonObject>
#include <QRegularExpression>

namespace {

QJsonObject chatMessage(const char *role, const QString &content)
{
    QJsonObject m;
    m.insert(QLatin1String("role"), QLatin1String(role));
    m.insert(QLatin1String("content"), content);
    return m;
}

QString eolOf(const EditorTab *editor)
{
    switch (editor->eolMode()) {
    case QsciScintilla::EolWindows: return QStringLiteral("\r\n");
    case QsciScintilla::EolMac: return QStringLiteral("\r");
    default: return QStringLiteral("\n");
    }
}

} // namespace

AiCommenter::AiCommenter(AiClient *client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
    connect(m_client, &AiClient::chatFinished, this, &AiCommenter::onReply);
    connect(m_client, &AiClient::failed, this, &AiCommenter::onFailed);
}

QJsonArray AiCommenter::buildMessages(const QString &language, const LineOps::CommentSyntax &syntax,
                                      const QString &code)
{
    const QString system = QStringLiteral(
        "Tu ajoutes des commentaires à du code source.\n"
        "Règles :\n"
        "- Renvoie exactement le même code, sans rien y changer : ni noms, ni logique, ni "
        "indentation, ni mise en forme, ni lignes vides.\n"
        "- Ajoute seulement des commentaires utiles, %1, concis, dans la syntaxe "
        "de commentaire du langage, alignés sur l'indentation du code.\n"
        "- N'explique pas l'évidence ; dis à quoi sert le code et pourquoi.\n"
        "- Garde les commentaires déjà présents.\n"
        "- Réponds uniquement avec le code commenté : aucune phrase avant ou après, pas de "
        "bloc ```.").arg(Language::forAi());
    QString header = QStringLiteral("Langage : %1\n")
                         .arg(language.isEmpty() ? QStringLiteral("à déduire du code") : language);
    if (!syntax.line.isEmpty())
        header += QStringLiteral("Commentaires : lignes commençant par « %1 »\n").arg(syntax.line);
    else if (!syntax.blockStart.isEmpty())
        header += QStringLiteral("Commentaires : « %1 … %2 »\n").arg(syntax.blockStart, syntax.blockEnd);
    return {chatMessage("system", system), chatMessage("user", header + QLatin1Char('\n') + code)};
}

QString AiCommenter::extractCode(const QString &reply)
{
    QString text = reply;
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    static const QRegularExpression fence(QStringLiteral("```[^\\n]*\\n(.*?)\\n?```"),
                                          QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch m = fence.match(text);
    if (m.hasMatch())
        return m.captured(1);
    return text;
}

QString AiCommenter::fitToSelection(const QString &code, const QString &original, const QString &eol)
{
    QString text = code;
    while (text.endsWith(QLatin1Char('\n')))
        text.chop(1);
    // Retours à la ligne finaux de l'original (sélection de lignes entières).
    QString orig = original;
    orig.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    orig.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    qsizetype trailing = 0;
    while (trailing < orig.size() && orig.at(orig.size() - 1 - trailing) == QLatin1Char('\n'))
        ++trailing;
    text += QString(trailing, QLatin1Char('\n'));
    if (eol != QLatin1String("\n"))
        text.replace(QLatin1Char('\n'), eol);
    return text;
}

bool AiCommenter::start(EditorTab *editor, const AiSettings &settings)
{
    if (isBusy()) {
        Q_EMIT message(tr("IA : une requête est déjà en cours"));
        return false;
    }
    if (!editor || !editor->hasSelectedText()) {
        Q_EMIT message(tr("IA : sélectionner d'abord le code à commenter"));
        return false;
    }
    if (editor->SendScintilla(QsciScintilla::SCI_GETSELECTIONS) > 1) {
        Q_EMIT message(tr("IA : une seule sélection à la fois"));
        return false;
    }
    m_start = static_cast<int>(editor->SendScintilla(QsciScintilla::SCI_GETSELECTIONSTART));
    m_end = static_cast<int>(editor->SendScintilla(QsciScintilla::SCI_GETSELECTIONEND));
    m_original = editor->text(m_start, m_end);
    m_editor = editor;
    m_pending = true;
    if (!m_client->chat(settings, buildMessages(editor->language(), editor->commentSyntax(), m_original))) {
        // failed() déjà émis par le client (non configurée) et traité par onFailed ;
        // ou client occupé par une autre requête (test de connexion).
        if (m_pending) {
            reset();
            Q_EMIT message(tr("IA : une requête est déjà en cours"));
        }
        return false;
    }
    Q_EMIT message(tr("IA : commentaire en cours…"));
    return true;
}

void AiCommenter::onReply(const QString &content)
{
    if (!m_pending)
        return;   // réponse d'une autre requête
    EditorTab *editor = m_editor;
    const int start = m_start;
    const int end = m_end;
    const QString original = m_original;
    reset();

    if (!editor) {
        Q_EMIT message(tr("IA : onglet fermé, réponse écartée"));
    } else if (end > editor->length() || editor->text(start, end) != original) {
        Q_EMIT message(tr("IA : le code a changé pendant la requête, réponse écartée"));
    } else {
        const QString code = fitToSelection(extractCode(content), original, eolOf(editor));
        editor->beginUndoAction();
        editor->SendScintilla(QsciScintilla::SCI_SETSEL, start, end);
        editor->replaceSelectedText(code);
        const long newEnd = editor->SendScintilla(QsciScintilla::SCI_GETCURRENTPOS);
        editor->endUndoAction();
        editor->SendScintilla(QsciScintilla::SCI_SETSEL, start, newEnd);
        Q_EMIT message(tr("IA : code commenté (ctrl-z pour annuler)"));
    }
    Q_EMIT finished();
}

void AiCommenter::onFailed(const QString &error)
{
    if (!m_pending)
        return;
    reset();
    Q_EMIT message(error);
    Q_EMIT finished();
}

void AiCommenter::reset()
{
    m_pending = false;
    m_editor = nullptr;
    m_original.clear();
}
