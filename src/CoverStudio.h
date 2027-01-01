#pragma once
// Estúdio da capa: o editor completo da capa rápida (06/12/2026), portado do
// Lab "Ferramentas do Cover" (caminho 2, Estúdio). O Pe pediu o trilho com os
// Elementos desmontados: Modelos, Títulos, Fotos, Texto, Símbolo, Forma,
// Anel (31/12/2026), Imagem, Ajustes e Camadas. A gaveta mostra o trilho escolhido; a capa fica
// no meio da mesa e a camada escolhida ganha uma barra flutuante em cima dela,
// que abre um painel com a seção pedida (Texto, Acabamento, Forma, Efeitos...).
// Desfazer e refazer guardam a capa inteira (Ctrl+Z / Ctrl+Y).

#include "QuickCover.h"

#include <QDialog>
#include <QJsonObject>
#include <QPointer>
#include <QSet>
#include <QVector>

#include <functional>

class CoverStage;
class QButtonGroup;
class QFrame;
class QLabel;
class QScrollArea;
class QTimer;
class QToolButton;
class QVBoxLayout;

class CoverStudio : public QDialog {
    Q_OBJECT
public:
    CoverStudio(const QuickCover::Spec& spec, const QString& title, const QString& author, QWidget* parent = nullptr);

    QuickCover::Spec spec() const { return m_spec; }
    QString title() const { return m_title; }
    QString author() const { return m_author; }

public slots:
    void reject() override;

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    struct Snap { QuickCover::Spec spec; QString title, author; };
    using Getter = std::function<double()>;
    using Setter = std::function<void(double)>;
    using Fmt = std::function<QString(double)>;

    void buildUi();
    void applyStyle();

    // estado
    QuickCover::Layer* layer(const QString& id) { return m_spec.find(id); }
    QuickCover::Layer* cur() { return m_sel.isEmpty() ? nullptr : m_spec.find(m_sel); }
    void live();                  // mexeu (ainda sem virar passo do desfazer)
    void commit();                // vira passo do desfazer, se mudou
    void change();                // mudou e já vira passo
    void undo();
    void redo();
    void restore(const Snap& s);
    void select(const QString& id);
    void refreshAll();
    void refreshValues();
    void syncUndo();
    void scheduleCommit();
    void scheduleRebuild();       // gaveta e painel montados de novo (depois do clique)
    void addLayer(const QuickCover::Layer& l);
    void act(const QString& what);
    QString layerName(const QuickCover::Layer& l) const;
    void exportImage();
    void pickPhoto();
    void pickImageLayer();
    void updateWarning();

    // gaveta
    void setRail(const QString& key);
    void rebuildDrawer();
    QWidget* drawerModelos();
    QWidget* drawerTitulos();
    QWidget* drawerFotos();
    QWidget* drawerTexto();
    QWidget* drawerSimbolo();
    QWidget* drawerForma();
    QWidget* drawerAnel();
    QWidget* drawerImagem();
    QWidget* drawerAjustes();
    QWidget* drawerCamadas();

    // barra flutuante e painel
    void rebuildBar();
    void placeBar();
    QWidget* sectionContent(const QString& sec, const QString& id);
    void openFontMenu(QWidget* anchor, const QString& id);

    // controles
    QWidget* slider(const QString& label, double min, double max, double step, Getter get, Setter set, Fmt fmt = {});
    QWidget* sliderL(const QString& label, const QString& id, qreal QuickCover::Layer::* m, double min, double max, double step, Fmt fmt = {});
    QWidget* sliderLi(const QString& label, const QString& id, int QuickCover::Layer::* m, double min, double max, Fmt fmt = {});
    QWidget* pills(const QList<QPair<QString, QString>>& opts, std::function<QString()> get, std::function<void(const QString&)> set);
    QWidget* colorRow(const QString& label, std::function<QColor()> get, std::function<void(const QColor&)> set, const QString& title);
    QWidget* colorButton(std::function<QColor()> get, std::function<void(const QColor&)> set, const QString& title);
    QWidget* colorL(const QString& label, const QString& id, QColor QuickCover::Layer::* m, const QString& title);
    QWidget* section(const QString& id, const QString& title, QWidget* content, bool closedByDefault);
    QWidget* finishTiles(const QString& id);
    void setRingColor(const QString& id, const QColor& c);
    QString ringTarget() const;   // o anel que a gaveta troca (vazio = clicar põe um)
    QWidget* hint(const QString& text, QWidget* parent = nullptr);
    void pickColor(QWidget* anchor, std::function<QColor()> get, std::function<void(const QColor&)> set, const QString& title);

    QuickCover::Spec m_spec;
    QString m_title, m_author;
    QJsonObject m_initialJson;
    QString m_initialTitle, m_initialAuthor;
    QString m_sel;
    QVector<Snap> m_past, m_future;
    Snap m_last;
    bool m_dirty = false;

    QString m_rail = QStringLiteral("titulos");
    QString m_fsec;               // seção aberta no painel flutuante
    QSet<QString> m_openSecs, m_closedSecs;

    QVector<std::function<void()>> m_drawerBinds, m_floatBinds;
    QVector<std::function<void()>>* m_binds = nullptr;
    bool m_filling = false;

    QButtonGroup* m_railGroup = nullptr;
    QLabel* m_drawerCap = nullptr;
    QScrollArea* m_drawerScroll = nullptr;
    QFrame* m_desk = nullptr;
    CoverStage* m_stage = nullptr;
    QFrame* m_bar = nullptr;
    QFrame* m_float = nullptr;
    QLabel* m_floatTitle = nullptr;
    QScrollArea* m_floatScroll = nullptr;
    QLabel* m_warn = nullptr;
    QLabel* m_sizeNum = nullptr;
    QPointer<QToolButton> m_fontBtn;
    QLabel* m_toast = nullptr;
    QTimer* m_toastTimer = nullptr;
    void toast(const QString& text);
    QToolButton* m_undoBtn = nullptr;
    QToolButton* m_redoBtn = nullptr;
    QTimer* m_commitTimer = nullptr;
    QTimer* m_rebuildTimer = nullptr;
    QTimer* m_warnTimer = nullptr;
    QString m_warnText;
    bool m_rebuildDrawerPending = false;
    // a lista das Camadas marca a escolhida sem ser remontada (senão o
    // arraste pra reordenar morreria no primeiro clique)
    std::function<void(const QString&)> m_layerListSelect;
    QString m_floatKey;           // camada + seção do painel (pra manter a rolagem)
    int m_floatScrollPos = 0;
};
