#include "ai/AiReviewer.h"

#include "config/Language.h"
#include "ai/AiClient.h"
#include "editor/EditorTab.h"

#include <QJsonObject>

namespace {

QJsonObject chatMessage(const char *role, const QString &content)
{
    QJsonObject m;
    m.insert(QLatin1String("role"), QLatin1String(role));
    m.insert(QLatin1String("content"), content);
    return m;
}

QString systemPrompt(AiReviewer::Task task)
{
    if (task == AiReviewer::Task::Explain)
        return QStringLiteral(
            "Tu expliques du code source à un développeur, %1.\n"
            "Réponds en Markdown : d'abord une phrase qui résume ce que fait le code, puis les "
            "points importants (déroulé, entrées et sorties, effets de bord, subtilités).\n"
            "Sois concis. Cite les noms du code entre `backticks`. Ne réécris pas le code.").arg(Language::forAi());
    return QStringLiteral(
        "Tu relis du code source pour y trouver des bugs et des risques, %1.\n"
        "Cherche : erreurs de logique, cas limites non gérés, erreurs à l'exécution (valeur "
        "nulle, bornes, division par zéro, ressources non libérées, concurrence), failles de "
        "sécurité (injection, chemins, données non validées).\n"
        "Ignore le style, le nommage et la mise en forme.\n"
        "Les lignes sont numérotées (« 12| ») : cite ces numéros.\n"
        "Réponds en Markdown, un point par problème, du plus grave au moins grave : "
        "**ligne N — gravité (élevée, moyenne ou faible)** : le problème, puis la correction "
        "proposée (avec un court extrait de code si utile).\n"
        "Si tu ne trouves rien de sérieux, dis-le en une phrase. N'invente pas de problème.").arg(Language::forAi());
}

} // namespace

AiReviewer::AiReviewer(AiClient *client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
    connect(m_client, &AiClient::chatFinished, this, [this](const QString &content) {
        if (!m_pending)
            return;   // réponse d'une autre commande
        m_pending = false;
        Q_EMIT answered(content);
    });
    connect(m_client, &AiClient::failed, this, [this](const QString &error) {
        if (!m_pending)
            return;
        m_pending = false;
        Q_EMIT failed(error);
    });
}

QString AiReviewer::title(Task task)
{
    return task == Task::Explain ? tr("Explication") : tr("Vérification");
}

QString AiReviewer::numbered(const QString &code, int firstLine)
{
    QString text = code;
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const bool trailing = text.endsWith(QLatin1Char('\n'));
    if (trailing)
        text.chop(1);
    QStringList lines = text.split(QLatin1Char('\n'));
    for (qsizetype i = 0; i < lines.size(); ++i)
        lines[i] = QString::number(firstLine + i) + QLatin1String("| ") + lines[i];
    return lines.join(QLatin1Char('\n')) + (trailing ? QStringLiteral("\n") : QString());
}

QJsonArray AiReviewer::buildMessages(Task task, const QString &fileName, const QString &language,
                                     const QString &code, int firstLine)
{
    QString header;
    if (!fileName.isEmpty())
        header += QStringLiteral("Fichier : %1\n").arg(fileName);
    header += QStringLiteral("Langage : %1\n")
                  .arg(language.isEmpty() ? QStringLiteral("à déduire du code") : language);
    const QString body = task == Task::Check ? numbered(code, firstLine) : code;
    return {chatMessage("system", systemPrompt(task)), chatMessage("user", header + QLatin1Char('\n') + body)};
}

bool AiReviewer::start(EditorTab *editor, const AiSettings &settings, Task task)
{
    if (m_pending || m_client->isBusy()) {
        Q_EMIT message(tr("IA : une requête est déjà en cours"));
        return false;
    }
    if (!editor || !editor->hasSelectedText()) {
        Q_EMIT message(tr("IA : sélectionner d'abord le code"));
        return false;
    }
    if (editor->SendScintilla(QsciScintilla::SCI_GETSELECTIONS) > 1) {
        Q_EMIT message(tr("IA : une seule sélection à la fois"));
        return false;
    }
    int lineFrom = 0, indexFrom = 0, lineTo = 0, indexTo = 0;
    editor->getSelection(&lineFrom, &indexFrom, &lineTo, &indexTo);
    if (lineTo > lineFrom && indexTo == 0)
        --lineTo;   // sélection de lignes entières : la ligne suivante n'en fait pas partie
    const QString name = editor->displayName();
    const QString origin = lineFrom == lineTo ? tr("%1, ligne %2").arg(name).arg(lineFrom + 1)
                                              : tr("%1, lignes %2 à %3").arg(name).arg(lineFrom + 1).arg(lineTo + 1);
    const QJsonArray messages = buildMessages(task, editor->isUntitled() ? QString() : name, editor->language(),
                                              editor->selectedText(), lineFrom + 1);
    m_pending = true;
    if (!m_client->chat(settings, messages)) {
        // failed() déjà émis par le client (non configurée, URL invalide) et transmis.
        m_pending = false;
        return false;
    }
    Q_EMIT started(title(task), origin);
    return true;
}
