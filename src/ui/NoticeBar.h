#pragma once

// Bandeau orangé au-dessus des éditeurs : un texte et deux boutons, qui ne prennent pas le
// focus. Caché à la création. Base de DiskChangeBar ; sert aussi à la récupération.

#include <QFrame>

class QLabel;
class QPushButton;

class NoticeBar : public QFrame
{
    Q_OBJECT

public:
    explicit NoticeBar(QWidget *parent = nullptr);

    void setText(const QString &text);   // texte brut
    QString text() const;
    QPushButton *primaryButton() const { return m_primary; }
    QPushButton *secondaryButton() const { return m_secondary; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QLabel *m_label;   // enfants Qt
    QPushButton *m_primary;
    QPushButton *m_secondary;
};
