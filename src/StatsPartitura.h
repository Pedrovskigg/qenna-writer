#pragma once

#include <QColor>
#include <QPixmap>
#include <QSet>
#include <QString>
#include <QVector>
#include <QWidget>

// A "Partitura" do painel de Estatísticas (Lab 05/12/2026, escolhida pelo Pe):
//  - Lombada: o manuscrito desenhado como uma fita, cada capítulo com a
//    largura das próprias palavras e a parte de diálogo em laranja embaixo.
//  - Linhas: cada personagem é uma linha com uma bolinha por capítulo em que
//    aparece (maior = mais cenas), alinhada com a lombada.
//  - Lombada de um personagem: a mesma fita, pintada só onde ele está.
// Desenho todo em QPainter: as três partes precisam dividir exatamente as
// mesmas colunas, e com widgets soltos isso não fecha no pixel.
class StatsPartitura : public QWidget {
    Q_OBJECT
public:
    struct ChapterCol {
        QString manuscriptId;
        QString id;
        QString title;
        int words = 0;
        int dialoguePct = 0;
        int scenes = 1;
    };
    struct Row {
        QString elementId;
        QString name;       // nome completo (dica)
        QString shortName;  // o que cabe na coluna
        QColor color;
        QPixmap avatar;     // já circular, kAvatar px
        QVector<int> perChapter; // cenas em cada capítulo, na ordem de setChapters
        int pct = 0;
    };
    enum class Mode { Lombada, Rows, CharacterLombada };

    explicit StatsPartitura(Mode mode, QWidget* parent = nullptr);

    void setChapters(const QVector<ChapterCol>& chapters);
    void setRows(const QVector<Row>& rows);
    void setFocusRow(const Row& row); // modo CharacterLombada
    void setDimmed(const QSet<QString>& elementIds);
    // Lombada da visão geral: reserva à esquerda e à direita as colunas de
    // nome e porcentagem das linhas, pra fita ficar alinhada com elas.
    void setReserveColumns(bool on);

    static constexpr int kAvatar = 24;
    static QString shortNameFor(const QString& fullName);

signals:
    void chapterClicked(const QString& manuscriptId, const QString& chapterId);
    void chapterHovered(int index); // -1 = saiu de cima
    void rowClicked(const QString& elementId);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QRectF trackRect() const;
    QVector<QRectF> columns(const QRectF& track) const; // x/width de cada capítulo
    int chapterAt(const QPoint& p) const;
    int rowAt(const QPoint& p) const;
    void updateHeight();

    Mode m_mode;
    bool m_reserve = false;
    QVector<ChapterCol> m_chapters;
    QVector<Row> m_rows;
    Row m_focus;
    QSet<QString> m_dimmed;
    int m_hoverChapter = -1;
    int m_hoverRow = -1;
};
