#pragma once

// Commande qui exécute un script dans le terminal intégré (Bash, Python). Pur : rien n'est
// lancé ici (voir MainWindow::runScript et TerminalPanel::run).
//
// Forme : env -C '<dossier du script>' <interpréteur> <script>. env -C (coreutils) laisse le
// shell dans son dossier et se tape pareil dans bash, zsh et fish.
//
// Interpréteur : celui de la ligne #! s'il est connu (options gardées), sinon bash ou python3.
// L'environnement virtuel (.venv, venv) du script ou du projet remplace python / python3.
//
// Le nom du fichier et la ligne #! peuvent venir de n'importe qui : tout est entre apostrophes,
// et un caractère de contrôle (retour à la ligne, ctrl-c…), qui taperait une autre commande,
// fait refuser le tout.

#include <QString>

#include <optional>

class ScriptRunner
{
public:
    // Langage (LexerFactory) que l'on sait exécuter.
    static bool supports(const QString &language);
    // nullopt : langage non géré, ou caractère de contrôle. projectDir peut être vide.
    static std::optional<QString> command(const QString &language, const QString &path,
                                          const QString &firstLine, const QString &projectDir);
};
