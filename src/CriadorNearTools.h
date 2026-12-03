#pragma once

// Criador de Mundos — o painel da ferramenta aberta no ver de perto (Lab "Casa da galáxia", app.js: toolPanel):
// Aparência, Luas, Construções, Lugares; num sistema, Estrela e Planetas. Mora por cima da faixa, à esquerda.

#include <QAbstractButton>
#include <QColor>
#include <QPixmap>
#include <QWidget>

#include <functional>

class GalaxyWorld;
class QLineEdit;
class QScrollArea;
class StripView;
namespace galaxy { class Globes; }

// Uma amostra redonda (tipo de mundo, estrela) ou, com texto, um modelo do catálogo.
class AstroSwatch : public QAbstractButton {
public:
    struct Ink { QColor text, accent, hover; };
    AstroSwatch(const QPixmap& pm, const QString& text, bool on, const Ink& ink, QWidget* parent);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override { update(); }
    void leaveEvent(QEvent*) override { update(); }

private:
    QPixmap m_pm;
    bool m_on;
    Ink m_ink;
};
// As amostras de tipo de um mundo, e o botão dos anéis.
QWidget* worldSwatches(GalaxyWorld* world, galaxy::Globes* globes, const QString& key, const AstroSwatch::Ink& ink, QWidget* parent);

class NearTools : public QWidget {
    Q_OBJECT
public:
    NearTools(GalaxyWorld* world, galaxy::Globes* globes, StripView* view);
    void sync(const QString& sel);      // sel: a chave da ficha aberta
    void startRename(const QString& key);
    bool lists(const QString& key) const;   // a lista aberta mostra esse astro

signals:
    void picked(const QString& key);
    void addAsked(int kind, const QString& parent);   // GalaxyWorld::Kind
    void removeAsked(const QString& key);
    void focusAsked(const QString& key);
    void renamed(const QString& key, const QString& name);

protected:
    void paintEvent(QPaintEvent*) override;
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    QString signature(const QString& sel) const;
    void rebuild(const QString& sel);
    void place();
    void endRename(bool keep);
    QWidget* row(const QString& key, bool del, bool on, const QString& text);
    QWidget* sizeRow(const QString& key);

    GalaxyWorld* m_world;
    galaxy::Globes* m_globes;
    StripView* m_strip;
    QScrollArea* m_scroll;
    QWidget* m_in = nullptr;
    QString m_sig, m_sel, m_ren;
    QLineEdit* m_edit = nullptr;
};
