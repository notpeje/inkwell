#include "notebook/NewNoteDialog.h"

#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPushButton>

#include <algorithm>

NewNoteDialog::NewNoteDialog(const QStringList &templates, QWidget *parent)
    : QDialog(parent)
    , m_name(new QLineEdit(this))
    , m_templates(new QComboBox(this))
{
    setWindowTitle(tr("Nouvelle note"));
    m_name->setMinimumWidth(320);
    m_name->installEventFilter(this);
    m_templates->addItem(tr("Note vide"));
    for (const QString &name : templates)
        m_templates->addItem(name, name);
    m_templates->setToolTip(tr("Haut et bas depuis le nom. Modèles : dossier « Modèles » du cahier"));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
    ok->setText(tr("Créer"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Annuler"));
    ok->setEnabled(false);
    connect(m_name, &QLineEdit::textChanged, ok, [ok](const QString &text) { ok->setEnabled(!text.trimmed().isEmpty()); });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QFormLayout(this);
    layout->addRow(tr("Nom :"), m_name);
    layout->addRow(tr("Modèle :"), m_templates);
    layout->addRow(buttons);
    m_name->setFocus();
}

QString NewNoteDialog::name() const
{
    return m_name->text().trimmed();
}

QString NewNoteDialog::templateName() const
{
    return m_templates->currentData().toString();
}

bool NewNoteDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_name && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Up || key == Qt::Key_Down) {
            QApplication::sendEvent(m_templates, event);
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void NewNoteDialog::setTemplateName(const QString &name)
{
    m_templates->setCurrentIndex(std::max(0, m_templates->findData(name)));
}
