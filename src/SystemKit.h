#pragma once

// Criador de Mundos 3.0 — Sistemas (Grace, 04/12/2026). O que o Lab
// 5jLK4iyhYyxEz2kQcniCwY aprovou e não depende de janela: cor e ícone de cada
// uma das 12 áreas do Construtor, o rótulo de "Quem usa" que muda por área,
// o modelo de seções e perguntas de cada área e a numeração das regras
// (seções I, II, III; regras Art. 1, Art. 2 contínuas; sub-regra 1.1).
// Os dados continuam no ConstrutorStore (fonte única).

#include "ConstrutorStore.h"

#include <QColor>
#include <QHash>
#include <QList>
#include <QPixmap>
#include <QString>

namespace SystemKit {

const ConstrutorStore::Category& category(const QString& id);   // id desconhecido = "Outro"
QColor color(const QString& categoryId);
QPixmap icon(const QString& categoryId, const QColor& color, int px, qreal dpr);
QString usersLabel(const QString& categoryId);                  // "Praticantes", "Clero"...
int middleStop(const QString& categoryId);                      // onde um sistema novo nasce no espectro
int clampStop(const QString& categoryId, int index);

struct TplRule { QString name; QString hint; };
struct TplSection { QString name; QList<TplRule> rules; };
QList<TplSection> templateFor(const QString& categoryId);       // já traduzido
int templateRuleCount(const QString& categoryId);
QList<ConstrutorStore::Draft> templateDrafts(const QString& categoryId);

QString roman(int index);                                        // 0 → "I"
// id do nó → "I" (seção), "Art. 3" (regra), "3.1" (sub-regra)
QHash<QString, QString> numbering(const QList<ConstrutorStore::Node>& nodes);
int countRules(const QList<ConstrutorStore::Node>& nodes, bool hideSecret = false);
int countSections(const QList<ConstrutorStore::Node>& nodes);
// "Art. 3 · Frio no corpo" (vazio se o nó não existe)
QString ruleLabel(const ConstrutorStore::System& sys, const QString& nodeId);

} // namespace SystemKit
