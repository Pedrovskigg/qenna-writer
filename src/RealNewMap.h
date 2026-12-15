#pragma once

// A janela "Novo mapa › Mundo real" (14/12/2026, tela 1 do Lab "Mundo real no Criador"): a Terra de
// verdade, inteira ou só um país ou um estado, com a prévia no globo ao lado. Mora em cima do painel,
// como as janelas Novo mapa (Fantasia) e Nova galáxia, e é a terceira aba delas.

#include "RealWorld.h"

#include <QWidget>

#include <functional>

class MapView;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QToolButton;

namespace real {

class NewRealMap : public QWidget {
    Q_OBJECT
public:
    explicit NewRealMap(QWidget* parent);
    // first: o primeiro mapa do projeto (sem Cancelar nem fechar)
    void open(bool first);
    void dismiss();
    void applyTheme();

    std::function<void(const Scope&, const QString& name)> accepted;
    std::function<void()> dismissed;
    std::function<void()> wantFantasy;   // as outras abas da chave de cima
    std::function<void()> wantGalaxy;

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    bool eventFilter(QObject* o, QEvent* e) override;
    void mousePressEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void keyPressEvent(QKeyEvent*) override;

private:
    void build();
    void sync();
    void setType(const QString& type);
    void suggest();
    void choose(const QString& country, const QString& state);
    void preview(bool fly);
    void accept();

    QFrame* m_card = nullptr;
    MapView* m_map = nullptr;
    QLabel* m_cap = nullptr;          // "Brasil · país", embaixo da prévia
    QToolButton* m_globeChip = nullptr;
    QLabel* m_title = nullptr;
    QToolButton* m_close = nullptr;
    QToolButton *m_tabFan = nullptr, *m_tabGal = nullptr, *m_tabReal = nullptr;
    QToolButton *m_scWorld = nullptr, *m_scCountry = nullptr, *m_scState = nullptr;
    QWidget* m_pickBox = nullptr;
    QLabel* m_pickLab = nullptr;
    QLineEdit* m_pick = nullptr;
    QListWidget* m_sug = nullptr;
    QLabel* m_pickNote = nullptr;
    QToolButton* m_rest = nullptr;
    QLineEdit* m_name = nullptr;
    QPushButton* m_cancel = nullptr;
    QPushButton* m_go = nullptr;
    Scope m_s;
    bool m_first = false, m_loading = false;
};

} // namespace real
