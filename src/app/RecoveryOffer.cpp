#include "app/RecoveryOffer.h"

#include "app/BackupStore.h"
#include "ui/NoticeBar.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QPushButton>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("RecoveryOffer", text);
}

} // namespace

void RecoveryOffer::show(NoticeBar *bar, BackupStore *backups)
{
    const QList<BackupStore::Backup> &found = backups->findOrphans();
    if (found.isEmpty())
        return;
    QStringList names;
    for (const BackupStore::Backup &b : found) {
        if (names.size() == 5) {
            names << QStringLiteral("…");
            break;
        }
        names << (b.path.isEmpty() ? tr("sans titre") : QFileInfo(b.path).fileName());
    }
    bar->setText(tr("%1 texte(s) non enregistré(s) retrouvé(s) : %2")
                               .arg(found.size()).arg(names.join(QStringLiteral(", "))));
    bar->primaryButton()->setText(tr("Restaurer"));
    bar->primaryButton()->setToolTip(tr("Rouvrir ces textes sans toucher aux fichiers"));
    bar->secondaryButton()->setText(tr("Jeter"));
    bar->secondaryButton()->setToolTip(tr("Effacer définitivement ces copies de secours"));
    QObject::connect(bar->primaryButton(), &QPushButton::clicked, bar, [bar, backups] {
        bar->hide();
        backups->restoreOrphans();
    });
    QObject::connect(bar->secondaryButton(), &QPushButton::clicked, bar, [bar, backups] {
        bar->hide();
        backups->discardOrphans();
    });
    bar->show();
}
