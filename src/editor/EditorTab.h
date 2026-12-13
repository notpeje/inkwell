#pragma once

// Un éditeur par fichier : chargement, enregistrement atomique (QSaveFile), état modifié.
// Un onglet sans chemin est un fichier « sans titre », à enregistrer sous un nom.

#include <Qsci/qsciscintilla.h>

class EditorTab : public QsciScintilla
{
    Q_OBJECT

public:
    explicit EditorTab(QWidget *parent = nullptr);

    // Charge un fichier (UTF-8). Un fichier absent donne un éditeur vide associé à ce
    // chemin : il sera créé au premier enregistrement. En cas d'échec, rien ne change.
    bool load(const QString &path, QString *error = nullptr);
    // Enregistre sous le chemin courant (échoue si l'onglet est sans titre).
    bool save(QString *error = nullptr);
    // Enregistre sous un nouveau chemin, qui devient le chemin de l'onglet.
    bool saveAs(const QString &path, QString *error = nullptr);

    QString filePath() const { return m_filePath; }
    bool isUntitled() const { return m_filePath.isEmpty(); }
    // Nom affiché dans l'onglet : nom du fichier, ou « sans titre ».
    QString displayName() const;

    // Chemin comparable pour éviter les doublons : canonique si le fichier existe.
    static QString normalizedPath(const QString &path);

Q_SIGNALS:
    void filePathChanged(const QString &path);

private:
    bool writeTo(const QString &path, QString *error);
    void setFilePath(const QString &path);

    QString m_filePath;
};
