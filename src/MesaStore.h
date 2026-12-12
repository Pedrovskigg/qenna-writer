#pragma once

#include "LousaTypes.h"

#include <QByteArray>
#include <QString>
#include <QVector>

// A MESA (12/12/2026): o que está em cima dela. Cada projeto tem a sua
// (<projeto>/mesa.json); a nota com o alfinete dourado aparece em todos e mora
// fora dos projetos (mesa-global.json, na pasta de dados do app).
// O card é o mesmo da Lousa (CanvasCard, gravado pela LousaCardIO): por isso
// uma nota passa da Mesa pra Lousa sem conversão.

// De onde a nota veio, quando nasceu de um item dos Recentes.
struct MesaOrigin {
    QString kind;     // RecentItem::kind
    QString id;
    QString docKey;
    QString text;     // o trecho, pra achar de novo se o original sumir
    QString where;
    bool isValid() const { return !kind.isEmpty(); }
};

struct MesaItem {
    CanvasCard card;
    // Posição em fração da área das notas: a janela muda de tamanho e as notas
    // continuam no mesmo canto da mesa.
    qreal      fx = 0.1;
    qreal      fy = 0.1;
    MesaOrigin origin;
    bool       everywhere = false;   // alfinete: aparece em todos os projetos
    qint64     trashedAt  = 0;       // 0 = em cima da mesa
    int        layer = 0;            // ordem no monte, gravada: as de todos os projetos moram em outro arquivo
};

struct MesaState {
    QVector<MesaItem> items;
    QVector<MesaItem> trash;   // nada some de vez: o que foi jogado fora fica aqui
    bool sameAs(const MesaState& o) const;
};

class MesaStore {
public:
    void setProjectRoot(const QString& root);
    QString projectRoot() const { return m_root; }

    MesaState load();
    // Só grava o arquivo que mudou de fato. Projeto sem mesa não ganha arquivo.
    void save(const MesaState& state);

    static QString globalPath();

private:
    QString projectPath() const;
    // false = o arquivo existe e não abriu: nada de gravar por cima dele.
    static bool readFile(const QString& path, bool everywhere, MesaState* out, QByteArray* raw);
    static void writeFile(const QString& path, const MesaState& state, bool everywhere, QByteArray* raw);

    QString    m_root;
    QByteArray m_rawProject;   // o que está gravado agora
    QByteArray m_rawGlobal;
    bool       m_projectOk = true;
    bool       m_globalOk  = true;
};
