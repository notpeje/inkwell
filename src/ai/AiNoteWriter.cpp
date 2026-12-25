#include "ai/AiNoteWriter.h"

#include "ai/AiClient.h"
#include "ai/AiCommenter.h"
#include "editor/EditorTab.h"
#include "notebook/FrontMatter.h"
#include "notebook/WikiLinks.h"

#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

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

QString unixLines(QString text)
{
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return text;
}

// Liens [[…]] et ![[…]] tels qu'écrits.
QSet<QString> linksOf(const QString &text)
{
    QSet<QString> links;
    for (const WikiLinks::Link &link : WikiLinks::parse(text))
        links.insert(text.mid(link.start, link.length));
    return links;
}

QSet<QString> tagsOf(const QString &text)
{
    QSet<QString> tags;
    for (const QString &tag : WikiLinks::read(text).tags)
        tags.insert(tag.toLower());
    return tags;
}

QStringList urlsOf(const QString &text)
{
    static const QRegularExpression url(QStringLiteral("https?://[^\\s<>()\\[\\]\"'`]+"));
    QStringList urls;
    for (auto it = url.globalMatch(text); it.hasNext();) {
        QString found = it.next().captured();
        while (!found.isEmpty() && QStringLiteral(".,;:!?").contains(found.back()))
            found.chop(1);
        urls << found;
    }
    return urls;
}

// Cases à cocher : cochées, et non cochées qui ont un texte (celles du modèle sont vides).
struct Tasks
{
    int done = 0;
    int open = 0;
};

Tasks tasksOf(const QString &text)
{
    static const QRegularExpression task(QStringLiteral("^[ \\t]*[-*+][ \\t]+\\[([ xX])\\][ \\t]*(\\S?)"),
                                         QRegularExpression::MultilineOption);
    Tasks tasks;
    for (auto it = task.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        if (m.captured(1) != QLatin1String(" "))
            ++tasks.done;
        else if (!m.captured(2).isEmpty())
            ++tasks.open;
    }
    return tasks;
}

// Adresses mail, en minuscules.
QSet<QString> mailsOf(const QString &text)
{
    static const QRegularExpression mail(QStringLiteral("[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\\.[A-Za-z0-9-]+)*\\.[A-Za-z]{2,}"));
    QSet<QString> mails;
    for (auto it = mail.globalMatch(text); it.hasNext();)
        mails.insert(it.next().captured().toLower());
    return mails;
}

// Numéros de téléphone : « + » et indicatif, ou « 0 », puis des chiffres séparés au plus par
// des espaces, points, tirets ou parenthèses (« +33 (0)6 12 34 56 78 », « 06.12.34.56.78 ») ;
// de 9 à 15 chiffres en tout (« 0 » et 8 à 10 chiffres). Pas de numéro qui commence au
// milieu d'une date (« 2026-12-05 ») ni qui déborde sur un nombre collé par un point ou un
// tiret (« 05.12.2026 14.30 ») ; deux numéros à la suite restent deux numéros. Gardés par
// leurs 9 derniers chiffres : « +33 6… » et « 06… » sont le même numéro.
QSet<QString> phonesOf(const QString &text)
{
    static const QRegularExpression phone(
        QStringLiteral("(?<![\\w+])(?<!\\d[.\\-/])"
                       "(?:\\+\\d{1,3}(?:[ .\\-]{0,2}\\(?\\d\\)?){7,12}|0(?:[ .\\-]{0,2}\\(?\\d\\)?){8,10})"
                       "(?![.\\-]?\\d)(?!\\w)"));
    QSet<QString> phones;
    for (auto it = phone.globalMatch(text); it.hasNext();) {
        QString digits;
        for (const QChar c : it.next().captured()) {
            if (c.isDigit())
                digits += c;
        }
        if (digits.size() >= 9 && digits.size() <= 15)
            phones.insert(digits.right(9));
    }
    return phones;
}

} // namespace

AiNoteWriter::AiNoteWriter(AiClient *client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
    connect(m_client, &AiClient::chatFinished, this, &AiNoteWriter::onReply);
    connect(m_client, &AiClient::failed, this, &AiNoteWriter::onFailed);
}

QJsonArray AiNoteWriter::buildMessages(const QString &note, const QString &templateText, const QString &fileName,
                                       Mode mode, const QDate &today)
{
    if (mode == Mode::Draft) {
        const QString system = QStringLiteral(
            "Tu rédiges une fiche personnelle en Markdown à partir d'une note qui contient du texte "
            "brut collé : un mail, une signature, un extrait de document, des notes de réunion.\n"
            "Règles :\n"
            "- La fiche suit le modèle donné : en-tête YAML (entre deux lignes « --- ») avec les "
            "propriétés du modèle dans son ordre, puis les sections « ## » du modèle dans son ordre.\n"
            "- Remplis chaque propriété que le texte permet de remplir (téléphone, mail, adresse, "
            "ville, dates, lien…). Ce que le texte ne dit pas reste vide : n'invente rien.\n"
            "- Dates au format AAAA-MM-JJ ; une date relative (« vendredi prochain », « dans deux "
            "semaines ») se calcule d'après la date du jour donnée.\n"
            "- Les propriétés qui ont déjà une valeur (dont « type: ») sont recopiées telles quelles ; "
            "celles qui ne sont pas dans le modèle restent à la fin de l'en-tête.\n"
            "- Corps : garde le titre « # » de la note (ou tire-le du nom du fichier) ; range le "
            "contenu dans les sections du modèle, rédigé en phrases claires et correctes, dans la "
            "langue du texte. Garde tous les faits utiles : noms, dates, chiffres, décisions, "
            "demandes. Les actions à mener deviennent des cases « - [ ] » dans la section des "
            "tâches si le modèle en a une. Ce qui n'entre dans aucune section va à la fin.\n"
            "- Tu peux retirer les formules de politesse, la signature déjà passée dans l'en-tête, "
            "les mentions légales et l'historique cité du mail ; mais chaque adresse mail et chaque "
            "numéro de téléphone du texte doit rester, dans l'en-tête ou dans le corps.\n"
            "- Recopie tels quels : les liens [[…]] et ![[…]], les #tags, les adresses web, les blocs "
            "de code, et les cases à cocher « - [ ] » / « - [x] » avec leur état.\n"
            "- Les « {{titre}} », « {{date}} », « {{heure}} » et « {{curseur}} » du modèle (ou « {{title}} »… dans une autre langue) sont des "
            "emplacements : ne les recopie jamais.\n"
            "- Réponds uniquement avec la fiche complète : aucune phrase avant ou après, pas de bloc "
            "``` autour.");
        QString user = QStringLiteral("Fichier : %1\nDate du jour : %2\n\n")
                           .arg(fileName, (today.isValid() ? today : QDate::currentDate()).toString(Qt::ISODate));
        user += QStringLiteral("=== MODÈLE ===\n%1\n=== FIN DU MODÈLE ===\n\n").arg(templateText);
        user += QStringLiteral("=== NOTE ===\n%1\n=== FIN DE LA NOTE ===").arg(note);
        return {chatMessage("system", system), chatMessage("user", user)};
    }

    QString system = QStringLiteral(
        "Tu réécris une note personnelle écrite en Markdown.\n"
        "Règles :\n"
        "- Corrige l'orthographe, la grammaire et la ponctuation ; rends les phrases plus claires "
        "et plus fluides.\n"
        "- Garde le sens, la langue et le ton de la note ; pas de style commercial ni de "
        "formules creuses.\n"
        "- N'invente rien et ne retire rien : dates, chiffres, noms, faits et idées restent tous.\n"
        "- Recopie tels quels : les liens [[…]] et ![[…]], les #tags, les adresses web, les blocs "
        "de code, et les cases à cocher « - [ ] » / « - [x] » avec leur état.\n"
        "- En-tête YAML (entre deux lignes « --- ») : garde toutes les propriétés et leurs valeurs, "
        "sans les changer.\n");
    if (!templateText.isEmpty()) {
        system += QStringLiteral(
            "- La note suit le modèle donné : propriétés de l'en-tête dans l'ordre du modèle, "
            "celles qui manquent ajoutées vides, celles qui n'y sont pas gardées à la fin de "
            "l'en-tête ; sections « ## » du modèle dans son ordre, chaque passage de la note rangé "
            "dans la section qui lui convient ; ce qui n'entre dans aucune va à la fin. Les "
            "« {{titre}} », « {{date}} », « {{heure}} » et « {{curseur}} » du modèle (ou « {{title}} »… dans une autre langue) sont des "
            "emplacements : ne les recopie jamais.\n"
            "- Garde le titre « # » de la note.\n");
    } else {
        system += QStringLiteral(
            "- Mise en forme libre : un titre « # » s'il manque (tiré du nom du fichier), des "
            "sections « ## » seulement si la note est longue, des listes et des paragraphes "
            "propres, une ligne vide entre les blocs.\n");
    }
    system += QStringLiteral(
        "- Réponds uniquement avec la note réécrite, complète : aucune phrase avant ou après, "
        "pas de bloc ``` autour.");

    QString user = QStringLiteral("Fichier : %1\n\n").arg(fileName);
    if (!templateText.isEmpty())
        user += QStringLiteral("=== MODÈLE ===\n%1\n=== FIN DU MODÈLE ===\n\n").arg(templateText);
    user += QStringLiteral("=== NOTE ===\n%1\n=== FIN DE LA NOTE ===").arg(note);
    return {chatMessage("system", system), chatMessage("user", user)};
}

QString AiNoteWriter::extractText(const QString &reply)
{
    const QString text = unixLines(reply);
    const QString trimmed = text.trimmed();
    if (!trimmed.startsWith(QLatin1String("```")) || !trimmed.endsWith(QLatin1String("```")))
        return text;
    const qsizetype firstEnd = trimmed.indexOf(QLatin1Char('\n'));
    const qsizetype lastStart = trimmed.lastIndexOf(QLatin1Char('\n'));
    if (firstEnd < 0 || lastStart <= firstEnd || trimmed.mid(lastStart + 1).trimmed() != QLatin1String("```"))
        return text;
    const QString info = trimmed.mid(3, firstEnd - 3).trimmed().toLower();
    const QString inner = trimmed.mid(firstEnd + 1, lastStart - firstEnd - 1);
    // Note qui commence et finit par un bloc de code : seul un bloc annoncé comme Markdown,
    // ou sans autre bloc dedans, est l'emballage de la réponse.
    static const QRegularExpression fence(QStringLiteral("^[ \\t]*```"), QRegularExpression::MultilineOption);
    const bool markdown = info == QLatin1String("markdown") || info == QLatin1String("md");
    if (!markdown && (!info.isEmpty() || fence.match(inner).hasMatch()))
        return text;
    return inner + QLatin1Char('\n');
}

QString AiNoteWriter::check(const QString &original, const QString &proposal, Mode mode)
{
    if (proposal.trimmed().isEmpty())
        return tr("réponse vide");

    const FrontMatter::Properties after = FrontMatter::read(proposal);
    for (const auto &[key, value] : FrontMatter::read(original)) {
        if (!value.trimmed().isEmpty() && FrontMatter::value(after, key).trimmed() != value.trimmed())
            return tr("la propriété « %1 » a été perdue ou changée").arg(key);
    }
    const QSet<QString> links = linksOf(proposal);
    for (const QString &link : linksOf(original)) {
        if (!links.contains(link))
            return tr("le lien « %1 » a été perdu").arg(link);
    }
    const QSet<QString> tags = tagsOf(proposal);
    for (const QString &tag : tagsOf(original)) {
        if (!tags.contains(tag))
            return tr("le tag « #%1 » a été perdu").arg(tag);
    }
    for (const QString &url : urlsOf(original)) {
        if (!proposal.contains(url))
            return tr("l'adresse « %1 » a été perdue").arg(url);
    }
    const Tasks before = tasksOf(original);
    const Tasks now = tasksOf(proposal);
    if (now.done < before.done || now.open < before.open)
        return tr("une case à cocher a été perdue ou changée");
    if (mode == Mode::Draft) {
        // Adresse entière : « jo@… » ne se retrouve pas dans « bijo@… ».
        const QSet<QString> mails = mailsOf(proposal);
        for (const QString &mail : mailsOf(original)) {
            if (!mails.contains(mail))
                return tr("l'adresse mail « %1 » a été perdue").arg(mail);
        }
        const QSet<QString> phones = phonesOf(proposal);
        for (const QString &phone : phonesOf(original)) {
            if (!phones.contains(phone))
                return tr("un numéro de téléphone (…%1) a été perdu").arg(phone.right(4));
        }
        return {};
    }
    // Une réécriture garde tout : une note bien plus courte a été résumée.
    if (original.size() >= 200 && proposal.size() < original.size() / 2)
        return tr("la note a été raccourcie de plus de moitié");
    return {};
}

bool AiNoteWriter::start(EditorTab *editor, const AiSettings &settings, const QString &templateText, Mode mode)
{
    if (isBusy() || hasProposal()) {
        Q_EMIT message(tr("IA : une %1 est déjà en cours").arg(actionName()));
        return false;
    }
    if (!editor)
        return false;
    const QString text = editor->text();
    if (text.trimmed().isEmpty()) {
        Q_EMIT message(tr("IA : la note est vide"));
        return false;
    }
    if (text.size() > MaxSize) {
        Q_EMIT message(tr("IA : note trop longue pour l'IA (%1 Kio au plus)").arg(MaxSize / 1024));
        return false;
    }
    m_mode = mode;
    m_sent = text;
    m_original = unixLines(text);
    m_editor = editor;
    m_pending = true;
    if (!m_client->chat(settings, buildMessages(m_original, templateText, editor->displayName(), mode))) {
        // failed() déjà émis par le client (non configurée) et traité par onFailed ; ou
        // client occupé par une autre requête (test de connexion).
        if (m_pending) {
            reset();
            Q_EMIT message(tr("IA : une requête est déjà en cours"));
        }
        return false;
    }
    Q_EMIT started();
    Q_EMIT message(tr("IA : %1 en cours…").arg(actionName()));
    return true;
}

bool AiNoteWriter::isCurrent() const
{
    return m_editor && m_editor->text() == m_sent;
}

void AiNoteWriter::onReply(const QString &content)
{
    if (!m_pending)
        return;   // réponse d'une autre requête
    m_pending = false;
    QString error;
    if (!m_editor) {
        error = tr("IA : onglet fermé, réponse écartée");
    } else if (!isCurrent()) {
        error = tr("IA : la note a changé pendant la requête, réponse écartée");
    } else {
        m_proposal = AiCommenter::fitToSelection(extractText(content), m_original, QStringLiteral("\n"));
        const QString refused = check(m_original, m_proposal, m_mode);
        if (!refused.isEmpty())
            error = tr("IA : proposition refusée, %1").arg(refused);
        else if (m_proposal == m_original)
            error = tr("IA : rien à changer dans cette note");
    }
    if (!error.isEmpty()) {
        reset();
        Q_EMIT failed(error);
        Q_EMIT message(error);
        return;
    }
    m_hasProposal = true;
    Q_EMIT message(tr("IA : %1 proposée, à accepter (ctrl-entrée) ou refuser (échap)").arg(actionName()));
    Q_EMIT proposed(m_original, m_proposal);
}

void AiNoteWriter::onFailed(const QString &error)
{
    if (!m_pending)
        return;
    reset();
    Q_EMIT failed(error);
    Q_EMIT message(error);
}

bool AiNoteWriter::accept()
{
    if (!m_hasProposal)
        return false;
    EditorTab *editor = m_editor;
    const QString proposal = m_proposal;
    const bool current = isCurrent();
    const Mode mode = m_mode;
    reset();
    if (!current) {
        Q_EMIT message(editor ? tr("IA : la note a changé, proposition écartée")
                              : tr("IA : onglet fermé, proposition écartée"));
        return false;
    }
    const int line = static_cast<int>(editor->SendScintilla(
        QsciScintilla::SCI_LINEFROMPOSITION, editor->SendScintilla(QsciScintilla::SCI_GETCURRENTPOS)));
    const long first = editor->SendScintilla(QsciScintilla::SCI_GETFIRSTVISIBLELINE);
    QString text = proposal;
    const QString eol = eolOf(editor);
    if (eol != QLatin1String("\n"))
        text.replace(QLatin1Char('\n'), eol);
    editor->restoreText(text, editor->encoding());
    editor->setCursorPosition(std::min(line, editor->lines() - 1), 0);
    editor->SendScintilla(QsciScintilla::SCI_SETFIRSTVISIBLELINE, first);
    Q_EMIT message(mode == Mode::Draft ? tr("IA : fiche rédigée (ctrl-z pour annuler)")
                                       : tr("IA : note réécrite (ctrl-z pour annuler)"));
    return true;
}

void AiNoteWriter::reject()
{
    if (m_pending)
        m_client->cancel();   // sans signal : rien n'arrivera
    if (m_hasProposal)
        Q_EMIT message(tr("IA : %1 refusée, note inchangée").arg(actionName()));
    reset();
}

void AiNoteWriter::reset()
{
    m_pending = false;
    m_hasProposal = false;
    m_editor = nullptr;
    m_sent.clear();
    m_original.clear();
    m_proposal.clear();
}

QString AiNoteWriter::actionName() const
{
    return m_mode == Mode::Draft ? tr("rédaction") : tr("réécriture");
}
