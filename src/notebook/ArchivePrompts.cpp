#include "notebook/ArchivePrompts.h"

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("ArchivePrompts", text);
}

// Dialogue simple : un texte, des champs masqués, un message d'erreur, OK et Annuler.
class Form : public QDialog
{
public:
    Form(const QString &text, const QString &action, QWidget *window)
        : QDialog(window)
        , m_fields(new QVBoxLayout)
        , m_error(new QLabel(this))
        , m_buttons(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this))
    {
        setWindowTitle(tr("Cahier exporté"));
        auto *label = new QLabel(text, this);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        m_error->setTextFormat(Qt::PlainText);
        m_error->setWordWrap(true);
        m_error->hide();
        ok()->setText(action);
        ok()->setEnabled(false);
        m_buttons->button(QDialogButtonBox::Cancel)->setText(tr("Annuler"));
        connect(m_buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        auto *layout = new QVBoxLayout(this);
        layout->addWidget(label);
        layout->addLayout(m_fields);
        layout->addWidget(m_error);
        layout->addWidget(m_buttons);
        setMinimumWidth(420);
    }
    QLineEdit *addField(const QString &placeholder)
    {
        auto *field = new QLineEdit(this);
        field->setPlaceholderText(placeholder);
        field->setEchoMode(QLineEdit::Password);
        m_fields->addWidget(field);
        return field;
    }
    void setError(const QString &text)
    {
        m_error->setText(text);
        m_error->setVisible(!text.isEmpty());
    }
    QPushButton *ok() const { return m_buttons->button(QDialogButtonBox::Ok); }

private:
    QVBoxLayout *m_fields;
    QLabel *m_error;
    QDialogButtonBox *m_buttons;
};

} // namespace

ArchivePrompts ArchivePrompts::dialogs(QWidget *window)
{
    ArchivePrompts prompts;
    prompts.passphrase = [window](const QString &text, const QString &error) -> std::optional<QString> {
        Form form(text, tr("Ouvrir"), window);
        QLineEdit *field = form.addField(tr("Phrase de passe"));
        form.setError(error);
        QObject::connect(field, &QLineEdit::textChanged, &form,
                         [&form](const QString &value) { form.ok()->setEnabled(!value.isEmpty()); });
        field->setFocus();
        if (form.exec() != QDialog::Accepted)
            return {};
        return field->text();
    };
    prompts.newPassphrase = [window](const QString &text) -> std::optional<QString> {
        Form form(text, tr("Exporter"), window);
        QLineEdit *first = form.addField(tr("Phrase de passe (%1 caractères au moins)").arg(MinPassphrase));
        QLineEdit *second = form.addField(tr("La même, encore une fois"));
        const auto check = [&] {
            const bool same = first->text() == second->text();
            form.ok()->setEnabled(same && first->text().size() >= MinPassphrase);
            form.setError(same || second->text().isEmpty() ? QString() : tr("Les deux ne sont pas identiques"));
        };
        QObject::connect(first, &QLineEdit::textChanged, &form, check);
        QObject::connect(second, &QLineEdit::textChanged, &form, check);
        first->setFocus();
        if (form.exec() != QDialog::Accepted)
            return {};
        return first->text();
    };
    prompts.confirm = [window](const QString &question, const QString &action) {
        QMessageBox box(QMessageBox::Question, tr("Cahier"), question, QMessageBox::Cancel, window);
        box.setTextFormat(Qt::PlainText);
        box.button(QMessageBox::Cancel)->setText(tr("Annuler"));
        QPushButton *yes = box.addButton(action, QMessageBox::AcceptRole);
        box.setDefaultButton(QMessageBox::Cancel);
        box.exec();
        return box.clickedButton() == yes;
    };
    return prompts;
}
