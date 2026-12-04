#pragma once

// Criador de Mundos 3.0 — as Regras de um sistema (Grace, 04/12/2026), como no
// Lab dos Sistemas aprovado: o formato Enciclopédia (K2, 25/09) do Construtor.
//   - seções numeradas em romano (I, II, III) com nome editável;
//   - regras "Art. 1, Art. 2..." contínuas entre as seções; sub-regra "1.1";
//   - título e texto editáveis no lugar; regra vazia mostra a pergunta do
//     modelo da área, em itálico, e ela some quando a regra ganha texto;
//   - pílula ao passar o mouse: + abaixo, + dentro, subir, descer, segredo e
//     apagar (vai pra lixeira, com "Desfazer");
//   - trechos do manuscrito ligados à regra ("2 trechos no manuscrito ▾");
//   - nome de qualquer coisa do mundo no texto vira menção (cartão no mouse,
//     Ctrl+clique abre a ficha).
// Fonte única: lê e grava direto no ConstrutorStore. Digitar não refaz a lista
// (o foco nunca cai); só uma mudança de estrutura refaz.

#include "ConstrutorStore.h"

#include <QHash>
#include <QPointer>
#include <QSet>
#include <QWidget>

class WorldCatalog;
class WorldArticles;
class QScrollArea;
class QVBoxLayout;
class QLabel;
class QTimer;
class QLineEdit;
class RuleTextEdit;
class RuleRow;

class SystemRulesPane : public QWidget {
    Q_OBJECT
public:
    SystemRulesPane(WorldCatalog* catalog, WorldArticles* book, QWidget* parent = nullptr);

    void setSystem(const QString& systemId);
    QString systemId() const { return m_sys; }
    void setReaderMode(bool on);
    void externalChanged();
    void flush();
    void flashRule(const QString& nodeId);
    void applyTheme();
    void setTopWidget(QWidget* w);          // a chave "Regras | Artigos" mora em cima

signals:
    void navigateRequested(const QString& ownerKey);
    void mentionHovered(const QString& key, const QPoint& globalPos);
    void mentionLeft();

private:
    void rebuild();
    QString signature() const;
    void refreshTexts();
    void markDirty(const QString& nodeId);
    void saveNow();
    void add(const QString& how, const QString& nodeId);
    void move(const QString& nodeId, int delta);
    void toggleSecret(const QString& nodeId);
    void trash(const QString& nodeId);
    void undoTrash();
    QWidget* buildRule(QWidget* parent, const ConstrutorStore::Node& r, const QHash<QString, QString>& no, int depth);
    // depth > 0 = "Seção filha" do Construtor antigo (dentro de seção ou regra): ainda abre e edita
    QWidget* buildSectionHead(QWidget* parent, const ConstrutorStore::Node& s, const QHash<QString, QString>& no, int depth = 0);
    RuleTextEdit* makeText(QWidget* parent, const ConstrutorStore::Node& n, const QString& hint);
    ConstrutorStore* store() const;

    WorldCatalog* m_cat;
    WorldArticles* m_book;
    QString m_sys;
    bool m_reader = false;
    QString m_sig;
    QString m_focusId;                      // depois de refazer, o foco vai pro título deste nó
    QString m_flashId;
    QString m_openQuotes;                   // regra com os trechos abertos
    QString m_trashedId;                    // última coisa apagada (barra do Desfazer)
    QString m_trashedName;
    QSet<QString> m_dirty;
    QTimer* m_saveTimer = nullptr;
    QTimer* m_mentionTimer = nullptr;
    QScrollArea* m_scroll = nullptr;
    QVBoxLayout* m_outer = nullptr;
    QPointer<QWidget> m_top;
    QWidget* m_fixed = nullptr;             // aviso do leitor e o "Desfazer": ficam à vista, fora da rolagem
    QHash<QString, QPointer<QLineEdit>> m_names;
    QHash<QString, QPointer<RuleTextEdit>> m_texts;
    QHash<QString, QPointer<QWidget>> m_rows;
    QHash<QString, QString> m_lastHtml;     // o que foi lido/gravado: só recarrega se o store mudou por fora
    QHash<QString, QString> m_lastName;
};
