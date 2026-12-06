#pragma once

#include <QFrame>
#include <QString>
#include <QVector>

class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class GanchoDueStepper;
class QVBoxLayout;
class QWidget;

// Popup dos Ganchos, aberto pelo menu de seleção. Dois jeitos:
// - Marcar: mostra o trecho e pede um nome curto (já vem sugerido).
// - Cumprimento: mostra o trecho e a lista dos ganchos em aberto; clicar num
//   encerra o gancho. Embaixo, os já cumpridos, pra marcar o trecho como eco.
// Modelado no MemoryAddPopup.
class GanchoPopup : public QFrame
{
    Q_OBJECT
public:
    struct Option {
        QString id;
        QString title;
        QString subtitle;
    };

    explicit GanchoPopup(QWidget* parent = nullptr);

    void presentCreate(const QPoint& globalAnchor, const QString& selectedText,
                       const QString& sourceLabel, const QString& suggestedName);
    void presentFulfill(const QPoint& globalAnchor, const QString& selectedText,
                        const QString& sourceLabel, const QVector<Option>& open,
                        const QVector<Option>& paid);

signals:
    // dueIn: fechar em até N capítulos depois deste (0 = sem prazo).
    void createConfirmed(QString name, int dueIn);
    void fulfillChosen(QString ganchoId, bool echo);
    void cancelled();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void applyTheme();

private:
    void buildUi();
    void setCommon(const QString& selectedText, const QString& sourceLabel);
    void clearOptions();
    void addOptionSection(const QString& title, const QVector<Option>& options, bool echo);
    void placeAt(const QPoint& globalAnchor);
    void emitCreate();

    QLabel* m_header = nullptr;
    QLabel* m_source = nullptr;
    QLabel* m_preview = nullptr;
    QWidget* m_createBox = nullptr;
    QLineEdit* m_nameEdit = nullptr;
    GanchoDueStepper* m_dueSpin = nullptr;
    QWidget* m_fulfillBox = nullptr;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_optionsHost = nullptr;
    QVBoxLayout* m_optionsLay = nullptr;
    QLabel* m_empty = nullptr;
    QPushButton* m_okBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;
};
