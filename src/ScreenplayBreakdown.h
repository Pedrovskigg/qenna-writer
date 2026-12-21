#pragma once

#include "A11y.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QWidget>

struct Element;
class QToolButton;
class QLabel;

// Breakdown do roteiro (o relatório de produção): quem fala quanto e em quais
// cenas, cada cena com local, INT/EXT, dia/noite e tamanho em oitavos de
// página, e quantas cenas cada local tem. Fica no painel de Estatísticas,
// só em projeto de roteiro.
namespace ScreenplayBreakdownData {

struct SceneRow {
    int number = 0;
    QString heading;
    QString location;
    bool interior = false;
    bool exterior = false;
    bool night = false;
    QStringList speakers;   // nomes de exibição, na ordem em que falam
    QStringList speakerKeys; // personagem (ficha) de cada nome acima — um nome por pessoa
    qreal pages = 0;        // tamanho, em páginas do formato padrão
    QString manuscriptId;
    QString chapterId;
    int sceneIndex = 0;     // índice da cena no capítulo (pra abrir)
    bool chapterHasScenes = false;
};

struct CastRow {
    QString name;           // nome do personagem (ou a deixa, se figurante)
    QString elementId;      // vazio = figurante
    QString image;          // foto (data URL), se houver
    int lines = 0;
    QSet<int> scenes;       // números das cenas
};

struct LocationRow {
    QString location;
    int scenes = 0, day = 0, night = 0;
};

struct Data {
    QList<SceneRow> scenes;
    QList<CastRow> cast;    // mais falas primeiro
    QList<LocationRow> locations;
    int totalLines = 0;
    qreal totalPages = 0;
};

struct ChapterInput {
    QString manuscriptId;
    QString chapterId;
    QString html;
};

Data compute(const QList<ChapterInput>& chapters, const QList<Element>& elements);

// "1 5/8", "3/8", "1": oitavos de página, como a produção mede.
QString eighths(qreal pages);

}

// Leitor de tela (21/12/2026): cada linha da aba aberta (cena, personagem,
// local) é um item; setas andam, Enter abre a cena ou acende o personagem.
class ScreenplayBreakdown : public QWidget, public A11yItemSource {
    Q_OBJECT
public:
    explicit ScreenplayBreakdown(QWidget* parent = nullptr);
    void setData(const ScreenplayBreakdownData::Data& data);

    int a11yCount() const override { return int(m_rowRects.size()); }
    QString a11yName(int i) const override;
    QString a11yDescription(int i) const override;
    QRect a11yRect(int i) const override { return m_rowRects.value(i); }
    bool a11ySelected(int i) const override { return m_view == View::Cast && i == m_focusCast; }
    int a11yFocus() const override { return m_rowRects.isEmpty() ? -1 : qBound(0, m_kb, int(m_rowRects.size()) - 1); }
    void a11yActivate(int i) override;

signals:
    void sceneActivated(QString manuscriptId, QString chapterId, int sceneIndex, bool chapterHasScenes);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    enum class View { Cast, Scenes, Locations };
    void setView(View v);
    void paintBody();
    void relayout();
    int contentHeight() const;

    ScreenplayBreakdownData::Data m_data;
    View m_view = View::Scenes;
    QToolButton* m_btnCast = nullptr;
    QToolButton* m_btnScenes = nullptr;
    QToolButton* m_btnLocations = nullptr;
    QLabel* m_summary = nullptr;
    int m_headerH = 0;
    // Personagem escolhido na aba Elenco: a aba Cenas acende só as dele.
    int m_focusCast = -1;
    int m_hover = -1;
    QList<QRect> m_rowRects;
    int m_kb = 0;
    bool m_keyboard = false;
};
