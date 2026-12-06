#pragma once

#include <QObject>
#include <QPointer>
#include <QHash>
#include <QString>
#include <QVector>

class QSoundEffect;
class QTextEdit;

// Os sons do Qenna's 100 Typist: tecla, espaço, apagar, campainha e o carro
// voltando. Sintetizados como no Lab (ruído filtrado + um baque grave, sem
// gravação de ninguém), gravados uma vez em WAV no cache e tocados com
// QSoundEffect, que é o caminho de menor atraso do Qt.
class TypistSound : public QObject {
    Q_OBJECT
public:
    static TypistSound* instance();

    void key();
    void space();
    void back();
    void bell();
    void carriageReturn(bool shortRun);

    // Fora do tema (05/12/2026, pedido do Pe: "libera ele geral"): ligado no
    // Som Imersivo, o editor faz o som da máquina em qualquer tema. No Qenna's
    // 100 Typist quem manda é o som do próprio tema (a máquina toca sozinha).
    static bool everywhere();
    static void setEverywhere(bool on);
    static int everywhereVolume();
    static void setEverywhereVolume(int percent);
    void attachEditor(QTextEdit* editor);

signals:
    void everywhereChanged();

protected:
    bool eventFilter(QObject* obj, QEvent* ev) override;

private:
    explicit TypistSound(QObject* parent = nullptr);
    void play(const QString& name);
    bool ensure();
    QString m_dir;
    bool m_ready = false;
    bool m_failed = false;
    QHash<QString, QVector<QSoundEffect*>> m_fx;
    QHash<QString, int> m_next;
    int m_keyVariant = 0;
    QPointer<QTextEdit> m_editor;
    // pra campainha: a linha e a coluna do cursor na última tecla
    bool m_haveLast = false;
    int m_lastLineY = 0, m_lastX = 0;
};
