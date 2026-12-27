#include "app/KeymapManager.h"

#include "app/CommandRegistry.h"

#include <QAction>
#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

#include <optional>

namespace {

// Nom d'une touche en notation Atom → nom portable de Qt ; vide si inconnu.
QString qtKeyName(const QString &key)
{
    static const QHash<QString, QString> names = {
        {QStringLiteral("up"), QStringLiteral("Up")},
        {QStringLiteral("down"), QStringLiteral("Down")},
        {QStringLiteral("left"), QStringLiteral("Left")},
        {QStringLiteral("right"), QStringLiteral("Right")},
        {QStringLiteral("home"), QStringLiteral("Home")},
        {QStringLiteral("end"), QStringLiteral("End")},
        {QStringLiteral("pageup"), QStringLiteral("PgUp")},
        {QStringLiteral("pagedown"), QStringLiteral("PgDown")},
        {QStringLiteral("enter"), QStringLiteral("Return")},
        {QStringLiteral("return"), QStringLiteral("Return")},
        {QStringLiteral("escape"), QStringLiteral("Esc")},
        {QStringLiteral("esc"), QStringLiteral("Esc")},
        {QStringLiteral("tab"), QStringLiteral("Tab")},
        {QStringLiteral("space"), QStringLiteral("Space")},
        {QStringLiteral("backspace"), QStringLiteral("Backspace")},
        {QStringLiteral("delete"), QStringLiteral("Del")},
        {QStringLiteral("del"), QStringLiteral("Del")},
        {QStringLiteral("insert"), QStringLiteral("Ins")},
    };
    if (key.size() == 1)
        return key.toUpper();   // lettre, chiffre ou ponctuation
    static const QRegularExpression fn(QStringLiteral("^f([1-9]|[12][0-9]|3[0-5])$"));
    if (fn.match(key).hasMatch())
        return key.toUpper();
    return names.value(key);
}

// Une frappe (« ctrl-shift-k ») → combinaison Qt ; nullopt si illisible.
std::optional<QKeyCombination> parseStroke(const QString &stroke)
{
    QString key;
    QString mods;
    if (stroke == QLatin1String("-")) {
        key = stroke;
    } else if (stroke.endsWith(QLatin1String("--"))) {   // « ctrl-- » : touche moins
        key = QStringLiteral("-");
        mods = stroke.chopped(2);
    } else {
        const qsizetype dash = stroke.lastIndexOf(QLatin1Char('-'));
        key = stroke.mid(dash + 1);
        mods = dash < 0 ? QString() : stroke.left(dash);
    }
    if (key.isEmpty())
        return std::nullopt;

    QStringList parts;
    if (!mods.isEmpty()) {
        for (const QString &m : mods.split(QLatin1Char('-'))) {
            QString name;
            if (m == QLatin1String("ctrl"))
                name = QStringLiteral("Ctrl");
            else if (m == QLatin1String("shift"))
                name = QStringLiteral("Shift");
            else if (m == QLatin1String("alt"))
                name = QStringLiteral("Alt");
            else if (m == QLatin1String("meta") || m == QLatin1String("super") || m == QLatin1String("cmd"))
                name = QStringLiteral("Meta");
            if (name.isEmpty() || parts.contains(name))
                return std::nullopt;
            parts << name;
        }
    }
    const QString keyName = qtKeyName(key);
    if (keyName.isEmpty())
        return std::nullopt;
    parts << keyName;

    const QKeySequence seq = QKeySequence::fromString(parts.join(QLatin1Char('+')), QKeySequence::PortableText);
    if (seq.count() != 1 || seq[0].key() == Qt::Key_unknown)
        return std::nullopt;
    return seq[0];
}

} // namespace

KeymapManager::KeymapManager(CommandRegistry *registry, QObject *parent)
    : QObject(parent)
    , m_registry(registry)
{
}

const QList<KeymapManager::Binding> &KeymapManager::defaultBindings()
{
    // Proches d'Atom/Pulsar. Une commande d'une étape à venir peut figurer ici avant
    // d'être enregistrée : elle est ignorée tant qu'elle n'existe pas.
    static const QList<Binding> bindings = {
        {QStringLiteral("application:new-file"), {QStringLiteral("ctrl-n")}},
        {QStringLiteral("application:open-file"), {QStringLiteral("ctrl-o")}},
        {QStringLiteral("application:open-folder"), {QStringLiteral("ctrl-shift-o")}},
        {QStringLiteral("core:save"), {QStringLiteral("ctrl-s")}},
        {QStringLiteral("core:save-as"), {QStringLiteral("ctrl-shift-s")}},
        {QStringLiteral("core:close"), {QStringLiteral("ctrl-w"), QStringLiteral("ctrl-f4")}},
        {QStringLiteral("application:quit"), {QStringLiteral("ctrl-q")}},
        // Recherche floue (fuzzy-finder et command-palette de Pulsar).
        {QStringLiteral("fuzzy-finder:toggle-file-finder"), {QStringLiteral("ctrl-p"), QStringLiteral("ctrl-t")}},
        {QStringLiteral("fuzzy-finder:toggle-buffer-finder"), {QStringLiteral("ctrl-b")}},
        {QStringLiteral("command-palette:toggle"), {QStringLiteral("ctrl-shift-p")}},
        {QStringLiteral("grammar-selector:show"), {QStringLiteral("ctrl-shift-l")}},
        {QStringLiteral("encoding-selector:show"), {QStringLiteral("ctrl-shift-u")}},
        {QStringLiteral("core:undo"), {QStringLiteral("ctrl-z")}},
        {QStringLiteral("core:redo"), {QStringLiteral("ctrl-y"), QStringLiteral("ctrl-shift-z")}},
        {QStringLiteral("core:cut"), {QStringLiteral("ctrl-x")}},
        {QStringLiteral("core:copy"), {QStringLiteral("ctrl-c")}},
        {QStringLiteral("core:paste"), {QStringLiteral("ctrl-v")}},
        {QStringLiteral("core:select-all"), {QStringLiteral("ctrl-a")}},
        {QStringLiteral("tree-view:toggle"), {QStringLiteral("ctrl-\\"), QStringLiteral("ctrl-k ctrl-b")}},
        // ² est la touche de ` en AZERTY.
        {QStringLiteral("terminal:toggle"), {QStringLiteral("ctrl-shift-t")}},
        {QStringLiteral("terminal:focus"), {QStringLiteral("alt-`"), QStringLiteral("alt-²")}},
        {QStringLiteral("notebook:new-drawing"), {QStringLiteral("ctrl-alt-n")}},
        {QStringLiteral("notebook:insert-drawing"), {QStringLiteral("ctrl-alt-e")}},
        // ctrl-alt-t ouvre un terminal et ctrl-alt-l verrouille l'écran sous Xfce.
        {QStringLiteral("notebook:todo"), {QStringLiteral("ctrl-alt-k")}},
        {QStringLiteral("notebook:follow-link"), {QStringLiteral("alt-enter")}},
        {QStringLiteral("notebook:backlinks"), {QStringLiteral("ctrl-alt-b")}},
        {QStringLiteral("notebook:table"), {QStringLiteral("ctrl-alt-g")}},
        {QStringLiteral("notebook:ai-rewrite"), {QStringLiteral("ctrl-alt-r")}},
        {QStringLiteral("notebook:ai-draft"), {QStringLiteral("ctrl-alt-d")}},
        {QStringLiteral("script:run"), {QStringLiteral("ctrl-shift-r")}},
        {QStringLiteral("notebook:toggle"), {QStringLiteral("ctrl-shift-n")}},   // propre à Inkwell
        {QStringLiteral("app:code"), {QStringLiteral("ctrl-shift-i")}},
        {QStringLiteral("app:agents"), {QStringLiteral("ctrl-shift-a")}},
        {QStringLiteral("agent:toggle"), {QStringLiteral("alt-shift-a")}},
        {QStringLiteral("symbols-view:toggle-file-symbols"), {QStringLiteral("ctrl-r")}},
        {QStringLiteral("go-to-line:toggle"), {QStringLiteral("ctrl-g")}},
        {QStringLiteral("markdown-preview:toggle"), {QStringLiteral("ctrl-shift-m")}},
        {QStringLiteral("git:changes"), {QStringLiteral("alt-shift-g")}},
        {QStringLiteral("git-diff:move-to-next-diff"), {QStringLiteral("alt-g down")}},
        {QStringLiteral("git-diff:move-to-previous-diff"), {QStringLiteral("alt-g up")}},
        {QStringLiteral("git-diff:revert-hunk"), {QStringLiteral("ctrl-alt-z")}},
        {QStringLiteral("linter:next-problem"), {QStringLiteral("f8")}},
        {QStringLiteral("linter:previous-problem"), {QStringLiteral("shift-f8")}},
        {QStringLiteral("git:graph"), {QStringLiteral("ctrl-shift-g")}},
        {QStringLiteral("pane:show-next-item"), {QStringLiteral("ctrl-pagedown")}},
        {QStringLiteral("pane:show-previous-item"), {QStringLiteral("ctrl-pageup")}},
        {QStringLiteral("pane:show-next-recently-used-item"), {QStringLiteral("ctrl-tab")}},
        {QStringLiteral("pane:show-previous-recently-used-item"), {QStringLiteral("ctrl-shift-tab")}},
        {QStringLiteral("window:focus-pane-on-left"), {QStringLiteral("ctrl-k ctrl-left")}},
        {QStringLiteral("window:focus-pane-on-right"), {QStringLiteral("ctrl-k ctrl-right")}},
        // Multi-curseur : find-and-replace et éditeur de Pulsar ; ctrl-alt-↑/↓ en plus
        // (Sublime, VS Code). ctrl-shift-l est au choix du langage, comme dans Pulsar.
        {QStringLiteral("find-and-replace:select-next"), {QStringLiteral("ctrl-d")}},
        {QStringLiteral("find-and-replace:select-all"), {QStringLiteral("alt-f3")}},
        {QStringLiteral("find-and-replace:select-skip"), {QStringLiteral("ctrl-k ctrl-d")}},
        {QStringLiteral("find-and-replace:select-undo"), {QStringLiteral("ctrl-u")}},
        {QStringLiteral("editor:add-selection-above"), {QStringLiteral("alt-shift-up"), QStringLiteral("ctrl-alt-up")}},
        {QStringLiteral("editor:add-selection-below"),
         {QStringLiteral("alt-shift-down"), QStringLiteral("ctrl-alt-down")}},
        {QStringLiteral("editor:select-line"), {QStringLiteral("ctrl-l")}},
        {QStringLiteral("editor:consolidate-selections"), {QStringLiteral("escape")}},
        // Lignes : Pulsar ; alt-↑/↓ en plus (VS Code).
        {QStringLiteral("editor:toggle-line-comments"), {QStringLiteral("ctrl-/")}},
        {QStringLiteral("editor:auto-indent"), {QStringLiteral("ctrl-alt-i")}},
        {QStringLiteral("editor:move-line-up"), {QStringLiteral("ctrl-up"), QStringLiteral("alt-up")}},
        {QStringLiteral("editor:move-line-down"), {QStringLiteral("ctrl-down"), QStringLiteral("alt-down")}},
        {QStringLiteral("editor:duplicate-lines"), {QStringLiteral("ctrl-shift-d")}},
        {QStringLiteral("editor:delete-line"), {QStringLiteral("ctrl-shift-k")}},
        {QStringLiteral("editor:join-lines"), {QStringLiteral("ctrl-j")}},
        // Complétion et snippets : autocomplete-plus et snippets de Pulsar. Tab et shift-Tab
        // (déployer, champ suivant / précédent) sont propres à l'éditeur.
        {QStringLiteral("autocomplete-plus:activate"), {QStringLiteral("ctrl-space")}},
        {QStringLiteral("snippets:available"), {QStringLiteral("alt-shift-s")}},
        // Rechercher / remplacer : find-and-replace de Pulsar ; ctrl-h en plus (VS Code).
        // Entrée, maj-entrée, alt-entrée et ctrl-entrée sont propres aux champs de la barre.
        {QStringLiteral("find-and-replace:show"), {QStringLiteral("ctrl-f")}},
        {QStringLiteral("find-and-replace:show-replace"), {QStringLiteral("ctrl-alt-f"), QStringLiteral("ctrl-h")}},
        {QStringLiteral("find-and-replace:find-next"), {QStringLiteral("f3")}},
        {QStringLiteral("find-and-replace:find-previous"), {QStringLiteral("shift-f3")}},
        {QStringLiteral("find-and-replace:find-next-selected"), {QStringLiteral("ctrl-f3")}},
        {QStringLiteral("find-and-replace:find-previous-selected"), {QStringLiteral("ctrl-shift-f3")}},
        {QStringLiteral("find-and-replace:use-selection-as-find-pattern"), {QStringLiteral("ctrl-e")}},
        {QStringLiteral("find-and-replace:use-selection-as-replace-pattern"), {QStringLiteral("ctrl-shift-e")}},
        {QStringLiteral("project-find:show"), {QStringLiteral("ctrl-shift-f")}},
        {QStringLiteral("find-and-replace:toggle-case-option"), {QStringLiteral("ctrl-alt-c")}},
        {QStringLiteral("find-and-replace:toggle-whole-word-option"), {QStringLiteral("ctrl-alt-w")}},
        {QStringLiteral("find-and-replace:toggle-regex-option"), {QStringLiteral("ctrl-alt-/")}},
    };
    return bindings;
}

QKeySequence KeymapManager::parse(const QString &keys)
{
    const QStringList strokes = keys.trimmed().toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (strokes.isEmpty() || strokes.size() > 4)
        return {};
    QKeyCombination combos[4] = {QKeyCombination::fromCombined(0), QKeyCombination::fromCombined(0),
                                 QKeyCombination::fromCombined(0), QKeyCombination::fromCombined(0)};
    for (qsizetype i = 0; i < strokes.size(); ++i) {
        const auto combo = parseStroke(strokes.at(i));
        if (!combo)
            return {};
        combos[i] = *combo;
    }
    return QKeySequence(combos[0], combos[1], combos[2], combos[3]);
}

QStringList KeymapManager::apply(const QJsonObject &overrides)
{
    QStringList warnings;

    // 1. Défauts des commandes enregistrées.
    QHash<QString, QList<QKeySequence>> keys;
    for (const QString &id : m_registry->ids())
        keys.insert(id, {});
    for (const Binding &b : defaultBindings()) {
        if (!keys.contains(b.first))
            continue;
        for (const QString &k : b.second)
            keys[b.first] << parse(k);
    }

    // 2. Surcharges (QJsonObject : ordre alphabétique des identifiants).
    QHash<QString, QList<QKeySequence>> overridden;
    QHash<QKeySequence, QString> taken;   // touche → commande surchargée qui la garde
    for (auto it = overrides.begin(); it != overrides.end(); ++it) {
        const QString id = it.key();
        if (!m_registry->contains(id)) {
            warnings << tr("keymap : commande inconnue « %1 »").arg(id);
            continue;
        }
        QStringList texts;
        bool typeOk = true;
        if (it.value().isString()) {
            if (!it.value().toString().trimmed().isEmpty())
                texts << it.value().toString();
        } else if (it.value().isArray()) {
            for (const QJsonValue &v : it.value().toArray()) {
                if (!v.isString()) {
                    typeOk = false;
                    break;
                }
                texts << v.toString();
            }
        } else {
            typeOk = false;
        }
        if (!typeOk) {
            warnings << tr("keymap : %1 : texte ou liste de textes attendu").arg(id);
            continue;
        }

        QList<QKeySequence> seqs;
        bool keysOk = true;
        for (const QString &t : texts) {
            const QKeySequence seq = parse(t);
            if (seq.isEmpty()) {
                warnings << tr("keymap : %1 : raccourci illisible « %2 »").arg(id, t);
                keysOk = false;
                break;
            }
            if (taken.contains(seq)) {
                warnings << tr("keymap : %1 : « %2 » déjà attribué à %3").arg(id, t, taken.value(seq));
                continue;
            }
            if (!seqs.contains(seq))
                seqs << seq;
        }
        if (!keysOk)
            continue;   // surcharge ignorée : la commande garde ses défauts
        for (const QKeySequence &s : seqs)
            taken.insert(s, id);
        overridden.insert(id, seqs);
    }

    // 3. Une touche prise par une surcharge quitte les défauts des autres commandes.
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        if (overridden.contains(it.key()))
            it.value() = overridden.value(it.key());
        else
            it.value().removeIf([&taken](const QKeySequence &s) { return taken.contains(s); });
    }

    // 4. Pose sur les actions.
    for (QAction *action : m_registry->actions())
        action->setShortcuts(keys.value(action->data().toString()));
    Q_EMIT shortcutsApplied();
    return warnings;
}

QList<QKeySequence> KeymapManager::allShortcuts() const
{
    QList<QKeySequence> all;
    for (const QAction *action : m_registry->actions())
        all << action->shortcuts();
    return all;
}

QList<QKeySequence> KeymapManager::shortcuts(const QString &id) const
{
    const QAction *a = m_registry->action(id);
    return a ? a->shortcuts() : QList<QKeySequence>();
}

QList<QKeySequence> KeymapManager::terminalShortcuts() const
{
    QList<QKeySequence> keys;
    for (const char *id : {"terminal:toggle", "terminal:focus", "agent:toggle", "git:changes", "git:graph",
                           "markdown-preview:toggle", "app:code", "notebook:toggle", "app:agents"})
        keys << shortcuts(QLatin1String(id));
    return keys;
}

QByteArray KeymapManager::configHelp() const
{
    QHash<QString, QStringList> defaults;
    for (const Binding &b : defaultBindings())
        defaults.insert(b.first, b.second);

    QStringList lines = tr("Raccourcis clavier : \"identifiant-de-commande\": \"ctrl-shift-x\".\n"
                           "Plusieurs touches : [\"ctrl-y\", \"ctrl-shift-z\"] ; \"\" ou [] retire le raccourci.\n"
                           "Modificateurs ctrl, shift, alt ; touches : lettres, chiffres, ponctuation, f1 à f12,\n"
                           "up, down, left, right, home, end, pageup, pagedown, enter, escape, tab, space,\n"
                           "backspace, delete, insert. Touche moins : \"ctrl--\". Enchaînement : \"ctrl-k ctrl-u\".\n"
                           "Une touche donnée ici est retirée des autres commandes qui l'avaient par défaut.\n"
                           "Exemple : \"keymap\": { \"core:save\": \"f2\", \"tree-view:toggle\": \"\" }")
                            .split(QLatin1Char('\n'));
    lines << QString() << tr("Commandes et raccourcis par défaut :");
    for (const QString &id : m_registry->ids()) {
        const QStringList keys = defaults.value(id);
        lines << QStringLiteral("  ") + id.leftJustified(26) + QLatin1Char(' ')
                     + (keys.isEmpty() ? QStringLiteral("—") : keys.join(QStringLiteral(", "))).leftJustified(28)
                     + QLatin1Char(' ') + m_registry->title(id);
    }

    QByteArray out;
    for (const QString &l : lines) {
        QString line = QStringLiteral("  //");
        if (!l.isEmpty())
            line += QLatin1Char(' ') + l;
        out += line.toUtf8() + '\n';
    }
    return out;
}
