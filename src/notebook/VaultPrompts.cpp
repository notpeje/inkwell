#include "notebook/VaultPrompts.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("VaultPrompts", text);
}

// Dialogue simple : un texte, des champs, un message d'erreur, OK et Annuler.
class Form : public QDialog
{
public:
    Form(const QString &text, const QString &action, QWidget *window)
        : QDialog(window)
        , m_fields(new QVBoxLayout)
        , m_error(new QLabel(this))
        , m_buttons(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this))
    {
        setWindowTitle(tr("Coffre du cahier"));
        auto *label = new QLabel(text, this);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        m_error->setTextFormat(Qt::PlainText);
        m_error->setWordWrap(true);
        m_error->hide();
        ok()->setText(action);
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
    QLineEdit *addField(const QString &placeholder, bool secret = true)
    {
        auto *field = new QLineEdit(this);
        field->setPlaceholderText(placeholder);
        if (secret)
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
    QDialogButtonBox *buttons() const { return m_buttons; }

private:
    QVBoxLayout *m_fields;
    QLabel *m_error;
    QDialogButtonBox *m_buttons;
};

// Clé de secours : ne se ferme qu'une fois notée.
class KeyDialog : public QDialog
{
public:
    KeyDialog(const QString &key, QWidget *window)
        : QDialog(window)
        , m_noted(new QCheckBox(tr("Je l'ai notée ailleurs que sur cet ordinateur"), this))
    {
        setWindowTitle(tr("Clé de secours"));
        auto *text = new QLabel(tr("Cette clé ouvre le coffre si le mot de passe est oublié. Sans elle et sans le mot de "
                                   "passe, les notes sont perdues : personne ne peut les retrouver.\n\n"
                                   "Elle n'est montrée qu'une fois. À garder sur papier ou dans un gestionnaire de mots "
                                   "de passe."), this);
        text->setWordWrap(true);
        QString grouped;
        for (int i = 0; i < key.size(); i += 8)
            grouped += key.mid(i, 8) + (i % 32 == 24 ? QLatin1Char('\n') : QLatin1Char(' '));
        auto *value = new QLabel(grouped.trimmed(), this);
        value->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        value->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        value->setAlignment(Qt::AlignCenter);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok, this);
        QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
        ok->setText(tr("Continuer"));
        ok->setEnabled(false);
        connect(m_noted, &QCheckBox::toggled, ok, &QPushButton::setEnabled);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        auto *layout = new QVBoxLayout(this);
        layout->setSpacing(12);
        text->setMinimumHeight(text->heightForWidth(460));   // texte replié : sa vraie hauteur
        layout->addWidget(text);
        layout->addWidget(value);
        layout->addWidget(m_noted);
        layout->addWidget(buttons);
        setMinimumWidth(500);
    }
    void reject() override
    {
        if (m_noted->isChecked())
            QDialog::reject();
    }

private:
    QCheckBox *m_noted;
};

} // namespace

VaultPrompts VaultPrompts::dialogs(QWidget *window)
{
    VaultPrompts prompts;
    prompts.password = [window](const QString &text, const QString &error) -> std::optional<Unlock> {
        Form form(text, tr("Ouvrir"), window);
        QLineEdit *field = form.addField(tr("Mot de passe"));
        form.setError(error);
        QPushButton *lost = form.buttons()->addButton(tr("Mot de passe oublié…"), QDialogButtonBox::ActionRole);
        lost->setAutoDefault(false);
        bool forgotten = false;
        QObject::connect(lost, &QPushButton::clicked, &form, [&] {
            forgotten = true;
            form.accept();
        });
        form.ok()->setEnabled(false);
        QObject::connect(field, &QLineEdit::textChanged, &form,
                         [&form](const QString &value) { form.ok()->setEnabled(!value.isEmpty()); });
        field->setFocus();
        if (form.exec() != QDialog::Accepted)
            return {};
        return Unlock{field->text(), forgotten};
    };
    prompts.newPassword = [window](const QString &text) -> std::optional<QString> {
        Form form(text, tr("Valider"), window);
        QLineEdit *first = form.addField(tr("Nouveau mot de passe (%1 caractères au moins)").arg(MinPassword));
        QLineEdit *second = form.addField(tr("Le même, encore une fois"));
        form.ok()->setEnabled(false);
        const auto check = [&] {
            const bool same = first->text() == second->text();
            form.ok()->setEnabled(same && first->text().size() >= MinPassword);
            form.setError(same || second->text().isEmpty() ? QString() : tr("Les deux ne sont pas identiques"));
        };
        QObject::connect(first, &QLineEdit::textChanged, &form, check);
        QObject::connect(second, &QLineEdit::textChanged, &form, check);
        first->setFocus();
        if (form.exec() != QDialog::Accepted)
            return {};
        return first->text();
    };
    prompts.rescueKey = [window](const QString &error) -> std::optional<QString> {
        Form form(tr("Clé de secours notée à la création du coffre. Un nouveau mot de passe sera demandé ensuite."),
                  tr("Continuer"), window);
        QLineEdit *field = form.addField(tr("64 caractères, espaces permis"), false);
        form.setError(error);
        field->setFocus();
        if (form.exec() != QDialog::Accepted)
            return {};
        return field->text();
    };
    prompts.showKey = [window](const QString &key) { KeyDialog(key, window).exec(); };
    prompts.confirm = [window](const QString &question, const QString &action) {
        QMessageBox box(QMessageBox::Question, tr("Coffre du cahier"), question, QMessageBox::Cancel, window);
        box.setTextFormat(Qt::PlainText);
        box.button(QMessageBox::Cancel)->setText(tr("Annuler"));
        QPushButton *yes = box.addButton(action, QMessageBox::AcceptRole);
        box.setDefaultButton(QMessageBox::Cancel);
        box.exec();
        return box.clickedButton() == yes;
    };
    return prompts;
}
