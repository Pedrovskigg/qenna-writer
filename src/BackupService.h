#pragma once

#include <QFile>
#include <QObject>
#include <QString>
#include <QStringList>

class QTimer;
class ZipWriter;

// Backup completo de projeto (zip da pasta inteira) — feature que existia no
// Mira 1 (via PowerShell Compress-Archive) e nunca foi portada pro Qenna.
// Reimplementada aqui em cima do ZipWriter que o app já usa pro EPUB, sem
// depender de shell externo.
//
// Nasceu do incidente de 2026-09-02/03 (ver memória "qenna-trash-bin-decision"
// fora do repo): a Lixeira protege contra exclusão *dentro* do app, mas não
// contra o usuário apagar a pasta do projeto por fora (Explorador de
// Arquivos, formatação de disco, etc.) — só um backup em OUTRO lugar
// protege disso de verdade. Por isso a pasta de destino é sempre escolhida
// pelo usuário (idealmente fora de Documentos/do projeto — outro disco,
// nuvem sincronizada, pendrive) e nunca sugerida como subpasta do próprio
// projeto por padrão.
//
// Configuração é GLOBAL (QSettings, não por-projeto): pasta de destino, modo
// e intervalo valem pra qualquer projeto aberto. Estado de "quando foi a
// última vez" é por-projeto (chave derivada do caminho do projeto).
namespace BackupService {

enum class Mode {
    Off,        // recurso desligado
    Automatic,  // zipa sozinho a cada intervalo
    Reminder,   // não zipa sozinho — só avisa (toast) pra usuário fazer manual
};

struct Settings {
    Mode mode = Mode::Off;
    QString folder;       // pasta de destino dos .zip
    int intervalMinutes = 1440; // 1 dia (desde 21/12/2026 dá pra 20 min, 40 min, horas)
    // Quantos backups de cada projeto ficam na pasta (0 = todos). Os mais antigos
    // vão pra Lixeira do computador, nunca apagados de vez (igual ao Mira 1, que
    // guardava N backups; pedido junto com os intervalos curtos, 21/12/2026).
    int keep = 0;
    // Fazer backup ao fechar o Qenna (o Mira 1 tinha; pedido do Pe, 21/12/2026).
    // Vale com o modo em Desligado também: é uma chave à parte.
    bool onClose = false;
};

Settings loadSettings();
void saveSettings(const Settings& s);

// Timestamp (epoch ms) do último backup bem-sucedido desse projeto, ou 0 se
// nunca rodou. Timestamp do último AVISO de lembrete (independente de ter
// rodado backup), ou 0.
qint64 lastBackupAt(const QString& projectRoot);
qint64 lastReminderAt(const QString& projectRoot);
void markBackupDone(const QString& projectRoot, qint64 whenMs);
void markReminderShown(const QString& projectRoot, qint64 whenMs);

// Algum arquivo do projeto mudou depois de sinceMs? (0 = nunca teve backup: sim.)
// Backup de 20 em 20 minutos não pode empilhar zips iguais enquanto ninguém escreve.
bool changedSince(const QString& projectRoot, const QString& destFolder, qint64 sinceMs);
// Deixa só os `keep` backups mais novos deste projeto em destFolder; os outros vão
// pra Lixeira do computador. Se a Lixeira não aceitar (pasta de rede, pendrive em
// alguns sistemas), o arquivo FICA: nada é apagado de vez. Devolve quantos foram.
int moveOldToTrash(const QString& projectRoot, const QString& destFolder, int keep);

// Zipa a pasta inteira do projeto em destFolder/<nome do projeto> - backup
// <dd-MM-yyyy HHmm>.zip, em fatias curtas, sem travar a janela. Cria destFolder
// se não existir. Se destFolder for uma subpasta do próprio projectRoot, ela é
// excluída do conteúdo zipado (pra não incluir o zip dentro dele mesmo).
class Job : public QObject {
    Q_OBJECT
public:
    Job(const QString& projectRoot, const QString& destFolder, QObject* parent = nullptr);
    ~Job() override;

    void start();
    void cancel();

signals:
    void progress(int percent, int filesDone, int filesTotal);
    // error vazio com ok=false quer dizer que foi cancelado. ok=false com zipPath
    // preenchido: algum arquivo não pôde ser lido e a cópia parcial foi guardada
    // como "(incompleto)" — nunca conta como backup feito.
    void finished(bool ok, const QString& zipPath, const QString& error);

private:
    void processSlice();
    void completeArchive();
    void fail(const QString& error);
    void finishWith(bool ok, const QString& error);
    void discardPartialFile();

    QString m_root;
    QString m_dest;
    qint64 m_startedAt = 0;   // o "feito" conta a partir do começo: o que mudou durante entra no próximo
    QString m_zipPath;
    bool m_destIsBlank = false;
    bool m_finished = false;
    bool m_partHandled = false;
    QStringList m_files;
    QStringList m_skipped; // caminhos relativos que não deu pra ler nem tentando de novo
    int m_next = 0;
    qint64 m_totalBytes = 0;
    qint64 m_doneBytes = 0;
    QFile m_part;
    QStringList m_manifest;   // "crc\ttamanho\tcaminho" de cada arquivo que entrou
    ZipWriter* m_zip = nullptr;
    QTimer* m_timer = nullptr;
};

} // namespace BackupService
