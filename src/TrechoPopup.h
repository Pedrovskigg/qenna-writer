#pragma once

#include <QFrame>
#include <QString>
#include <QStringList>

class QLabel;
class QTimer;
class QVBoxLayout;

// Balão de um trecho marcado (Trechos, 23/12/2026): abre com o mouse em cima
// do trecho, como o do marcador comentado, e traz o que dá pra fazer com ele.
//   Incerto:   ler a cena sem ele · contar nas palavras · fica · sai
//   Reescrita: as versões (Original, Versão 2...) · + nova · ficar com esta
class TrechoPopup : public QFrame
{
    Q_OBJECT
public:
    enum Action { ReadWithout, ToggleCount, Keep, Cut, SwitchVersion, NewVersion, PickVersion };

    explicit TrechoPopup(QWidget* parent = nullptr);

    void showIncerto(const QString& id, bool countWords, const QRect& anchorGlobal);
    void showReescrita(const QString& id, int versions, int current, const QRect& anchorGlobal);
    void scheduleClose();
    void cancelClose();
    QString currentId() const { return m_id; }

signals:
    void actionRequested(QString id, TrechoPopup::Action action, int arg);

protected:
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private slots:
    void applyTheme();

private:
    void clear();
    void addHead(const QString& text);
    void addRow(const QString& text, Action a, int arg = 0, bool toggle = false, bool on = false);
    void addNote(const QString& text);
    void addSeparator();
    void place(const QRect& anchorGlobal);

    QString m_id;
    QVBoxLayout* m_root = nullptr;
    QTimer* m_closeTimer = nullptr;
};
