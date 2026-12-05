#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include <QVector>

class QSoundEffect;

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
};
