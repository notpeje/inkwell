#include "opencode/NewAgentDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>

NewAgentDialog::NewAgentDialog(const QString &project, QWidget *parent)
    : QDialog(parent)
    , m_name(new QLineEdit(this))
    , m_place(new QComboBox(this))
{
    setWindowTitle(tr("Nouvel agent"));
    m_name->setMinimumWidth(320);
    m_name->setPlaceholderText(tr("relecteur"));
    m_place->addItem(tr("Partout"), false);
    if (!project.isEmpty())
        m_place->addItem(tr("Seulement dans %1").arg(project), true);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
    ok->setText(tr("Créer"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Annuler"));
    ok->setEnabled(false);
    connect(m_name, &QLineEdit::textChanged, ok, [this, ok] { ok->setEnabled(isValidName(name())); });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QFormLayout(this);
    layout->addRow(tr("Nom :"), m_name);
    layout->addRow(tr("Disponible :"), m_place);
    layout->addRow(buttons);
    m_name->setFocus();
}

QString NewAgentDialog::name() const
{
    return m_name->text().trimmed();
}

bool NewAgentDialog::inProject() const
{
    return m_place->currentData().toBool();
}

bool NewAgentDialog::isValidName(const QString &name)
{
    static const QRegularExpression valid(QStringLiteral("\\A[\\p{L}\\p{N}][\\p{L}\\p{N}._-]{0,63}\\z"));
    return valid.match(name).hasMatch();
}

QByteArray NewAgentDialog::content(const QString &name)
{
    return QStringLiteral("---\n"
                          "description: %1\n"
                          "mode: all\n"
                          "permissions:\n"
                          "  - action: external_directory\n"
                          "    resource: \"*\"\n"
                          "    effect: deny\n"
                          "  - action: subagent\n"
                          "    resource: \"*\"\n"
                          "    effect: deny\n"
                          "---\n\n"
                          "# %2\n\n")
        .arg(tr("À compléter"), name)
        .toUtf8();
}
