#pragma once

// Langue de l'interface. Les textes du code sont en français ; les autres langues sont les
// fichiers translations/ik_*.ts, compilés dans le programme (:/i18n/ik_*.qm).
//
// À installer avant la première fenêtre : les textes déjà affichés ne changent pas.

#include <QString>
#include <QStringList>

class QCoreApplication;

namespace Language {

// Codes des langues disponibles, « fr » d'abord.
QStringList codes();
// Nom d'une langue dans cette langue (« Deutsch ») ; vide si elle est inconnue.
QString nativeName(const QString &code);

// Langue à employer : celle de config.json (« language ») si elle est disponible, sinon la
// première connue parmi celles du système (« de-AT », « fr »…), sinon l'anglais.
QString pick(const QString &setting, const QStringList &system);

// Installe la langue pour toute l'application (textes d'Inkwell, dialogues de Qt, dates).
// setting vide : langue du système. Appelable plusieurs fois.
void install(QCoreApplication *app, const QString &setting);
QString current();

// « en français », « en anglais »… : langue demandée à l'IA, dont les consignes sont en français.
QString forAi();

} // namespace Language
