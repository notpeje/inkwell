#include "ui/AppBar.h"

#include "ui/RoundedPanel.h"

#include <QVBoxLayout>

AppBar::AppBar(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(RoundedPanel::Gap, RoundedPanel::Gap, 0, 0);
    layout->setSpacing(6);
    const QList<std::pair<App, QString>> apps = {{App::Code, tr("Code")},
                                                 {App::Notebook, tr("Cahier")},
                                                 {App::Transfer, tr("Transferts")},
                                                 {App::Mail, tr("Mail")}};
    for (const auto &[app, name] : apps) {
        auto *button = new AppButton(app, name, this);
        layout->addWidget(button);
        m_buttons << button;
        connect(button, &QAbstractButton::clicked, this, [this, app = app] {
            setCurrent(m_current);   // l'icône ne s'allume qu'une fois l'appli affichée
            Q_EMIT chosen(app);
        });
    }
    layout->addStretch(1);
    setCurrent(m_current);
}

void AppBar::setCurrent(App app)
{
    m_current = app;
    for (AppButton *button : m_buttons)
        button->setChecked(button->icon() == app);
}

AppButton *AppBar::button(App app) const
{
    for (AppButton *button : m_buttons) {
        if (button->icon() == app)
            return button;
    }
    return nullptr;
}
