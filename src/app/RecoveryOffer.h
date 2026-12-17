#pragma once

// Propose, dans un bandeau, les textes non enregistrés laissés par une fenêtre morte
// (BackupStore). Partagé par la fenêtre (mode code) et le cahier.

class BackupStore;
class NoticeBar;

namespace RecoveryOffer {

// Montre bar s'il y a quelque chose à retrouver. À appeler une fois ; non propriétaire.
void show(NoticeBar *bar, BackupStore *backups);

} // namespace RecoveryOffer
