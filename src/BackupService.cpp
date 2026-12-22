#include "BackupService.h"

#include "ZipWriter.h"

#include <algorithm>

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <QTimer>

namespace {

QString stateKey(const QString& prefix, const QString& projectRoot)
{
    const QString clean = QDir::cleanPath(projectRoot);
    const QByteArray hash = QCryptographicHash::hash(clean.toUtf8(), QCryptographicHash::Sha1).toHex();
    return prefix + QLatin1Char('/') + QString::fromLatin1(hash);
}

// Quanto tempo cada fatia pode segurar a janela antes de devolver a vez.
constexpr int kSliceMs = 12;

// Lê o arquivo inteiro. Antivírus, OneDrive/Dropbox ou outro programa às vezes
// seguram o arquivo por um instante: tenta de novo antes de desistir.
bool readWhole(const QString& path, QByteArray* out)
{
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (attempt) QThread::msleep(150);
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const qint64 expected = f.size();
        QByteArray data = f.readAll();
        const bool whole = f.error() == QFileDevice::NoError && data.size() >= expected;
        f.close();
        if (whole) {
            *out = std::move(data);
            return true;
        }
    }
    return false;
}

// Imagem, áudio e afins já vêm comprimidos: tentar de novo só gasta tempo.
bool worthCompressing(const QString& path)
{
    static const QSet<QString> packed = {
        QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("webp"),
        QStringLiteral("gif"), QStringLiteral("mp3"), QStringLiteral("ogg"), QStringLiteral("m4a"),
        QStringLiteral("mp4"), QStringLiteral("zip"), QStringLiteral("epub"), QStringLiteral("docx"),
        QStringLiteral("odt"), QStringLiteral("pdf"),
    };
    return !packed.contains(QFileInfo(path).suffix().toLower());
}

// O que entrou no último backup inteiro de cada projeto: caminho, tamanho e CRC.
// Mora nos dados do app (não no projeto nem na pasta do backup).
QString manifestPath(const QString& projectRoot)
{
    const QString clean = QDir::cleanPath(projectRoot);
    const QByteArray hash = QCryptographicHash::hash(clean.toUtf8(), QCryptographicHash::Sha1).toHex();
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/backup-manifests/") + QString::fromLatin1(hash) + QStringLiteral(".txt");
}

struct ManifestEntry { qint64 size = 0; quint32 crc = 0; };

bool loadManifest(const QString& projectRoot, QHash<QString, ManifestEntry>* out)
{
    QFile f(manifestPath(projectRoot));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream ts(&f);
    ts.setEncoding(QStringConverter::Utf8);
    while (!ts.atEnd()) {
        const QStringList parts = ts.readLine().split(QLatin1Char('\t'));
        if (parts.size() != 3) continue;
        out->insert(parts.at(2), { parts.at(1).toLongLong(), parts.at(0).toUInt() });
    }
    return true;
}

} // namespace

namespace BackupService {

Settings loadSettings()
{
    QSettings s;
    Settings out;
    out.mode = static_cast<Mode>(s.value(QStringLiteral("backup/mode"), 0).toInt());
    out.folder = s.value(QStringLiteral("backup/folder")).toString();
    out.intervalMinutes = s.value(QStringLiteral("backup/intervalMinutes"), 1440).toInt();
    if (out.intervalMinutes < 20) out.intervalMinutes = 20;
    out.keep = qMax(0, s.value(QStringLiteral("backup/keep"), 0).toInt());
    out.onClose = s.value(QStringLiteral("backup/onClose"), false).toBool();
    return out;
}

void saveSettings(const Settings& s)
{
    QSettings qs;
    qs.setValue(QStringLiteral("backup/mode"), static_cast<int>(s.mode));
    qs.setValue(QStringLiteral("backup/folder"), s.folder);
    qs.setValue(QStringLiteral("backup/intervalMinutes"), s.intervalMinutes);
    qs.setValue(QStringLiteral("backup/keep"), s.keep);
    qs.setValue(QStringLiteral("backup/onClose"), s.onClose);
}

// O app regrava alguns arquivos com o mesmo conteúdo (ao salvar e ao fechar: o
// glossário, os lembretes, os diálogos...). Pela data, tudo "mudou" sempre. Então,
// pra quem tem data nova, compara o conteúdo com o do último backup inteiro; só
// esses poucos arquivos são lidos.
bool changedSince(const QString& projectRoot, const QString& destFolder, qint64 sinceMs)
{
    if (sinceMs <= 0) return true;
    const QString root = QDir::cleanPath(projectRoot);
    const QString dest = QDir::cleanPath(destFolder);
    const bool destInsideRoot = !destFolder.trimmed().isEmpty()
        && (dest == root || dest.startsWith(root + QLatin1Char('/')));
    QHash<QString, ManifestEntry> before;
    const bool haveManifest = loadManifest(root, &before);
    const QDir rootDir(root);
    int seen = 0;
    QDirIterator it(root, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        if (destInsideRoot && QDir::cleanPath(path).startsWith(dest + QLatin1Char('/'))) continue;
        const QFileInfo fi = it.fileInfo();
        const bool newer = fi.lastModified().toMSecsSinceEpoch() > sinceMs;
        if (!haveManifest) {
            if (newer) return true;
            continue;
        }
        const auto e = before.constFind(rootDir.relativeFilePath(path));
        if (e == before.constEnd()) return true;   // arquivo novo
        ++seen;
        if (fi.size() != e->size) return true;
        if (!newer) continue;
        QByteArray data;
        if (!readWhole(path, &data) || ZipWriter::checksum(data) != e->crc) return true;
    }
    return haveManifest && seen != before.size();   // sumiu algum arquivo
}

int moveOldToTrash(const QString& projectRoot, const QString& destFolder, int keep)
{
    if (keep <= 0 || destFolder.trimmed().isEmpty()) return 0;
    const QString name = QFileInfo(QDir::cleanPath(projectRoot)).fileName();
    // Só os backups inteiros DESTE projeto, com o nome que o Qenna dá. Os
    // "(incompleto)" e qualquer outro arquivo da pasta ficam onde estão.
    const QRegularExpression ours(QStringLiteral("^%1 - backup \\d{2}-\\d{2}-\\d{4} \\d{4}\\.zip$")
                                      .arg(QRegularExpression::escape(name)));
    QFileInfoList zips;
    for (const QFileInfo& fi : QDir(destFolder).entryInfoList({ QStringLiteral("*.zip") }, QDir::Files))
        if (ours.match(fi.fileName()).hasMatch()) zips << fi;
    if (zips.size() <= keep) return 0;
    std::sort(zips.begin(), zips.end(), [](const QFileInfo& a, const QFileInfo& b) {
        return a.lastModified() > b.lastModified();
    });
    int moved = 0;
    for (int i = keep; i < zips.size(); ++i)
        if (QFile::moveToTrash(zips.at(i).absoluteFilePath())) ++moved;
    return moved;
}

qint64 lastBackupAt(const QString& projectRoot)
{
    return QSettings().value(stateKey(QStringLiteral("backup/lastRun"), projectRoot), 0).toLongLong();
}

qint64 lastReminderAt(const QString& projectRoot)
{
    return QSettings().value(stateKey(QStringLiteral("backup/lastReminder"), projectRoot), 0).toLongLong();
}

void markBackupDone(const QString& projectRoot, qint64 whenMs)
{
    QSettings().setValue(stateKey(QStringLiteral("backup/lastRun"), projectRoot), whenMs);
}

void markReminderShown(const QString& projectRoot, qint64 whenMs)
{
    QSettings().setValue(stateKey(QStringLiteral("backup/lastReminder"), projectRoot), whenMs);
}

Job::Job(const QString& projectRoot, const QString& destFolder, QObject* parent)
    : QObject(parent)
    , m_root(QDir::cleanPath(projectRoot))
    , m_dest(QDir::cleanPath(destFolder))
    , m_destIsBlank(destFolder.trimmed().isEmpty())
    , m_zip(new ZipWriter)
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(0);
    connect(m_timer, &QTimer::timeout, this, &Job::processSlice);
}

Job::~Job()
{
    discardPartialFile();
    delete m_zip;
}

void Job::start()
{
    if (!QDir(m_root).exists()) {
        fail(tr("Pasta do projeto não encontrada."));
        return;
    }
    if (m_destIsBlank) {
        fail(tr("Nenhuma pasta de destino configurada para o backup."));
        return;
    }
    if (!QDir().mkpath(m_dest)) {
        fail(tr("Não foi possível criar a pasta de destino: %1").arg(m_dest));
        return;
    }

    // Se o destino cair dentro do próprio projeto, o conteúdo já escrito ali
    // (backups anteriores) não deve entrar de novo dentro do zip novo.
    const bool destInsideRoot = m_dest == m_root || m_dest.startsWith(m_root + QLatin1Char('/'));
    QDirIterator it(m_root, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString filePath = it.next();
        if (destInsideRoot && QDir::cleanPath(filePath).startsWith(m_dest + QLatin1Char('/'))) continue;
        m_files.append(filePath);
        m_totalBytes += it.fileInfo().size();
    }
    if (m_files.isEmpty()) {
        fail(tr("A pasta do projeto está vazia — nada para incluir no backup."));
        return;
    }
    m_startedAt = QDateTime::currentMSecsSinceEpoch();

    const QString projectName = QFileInfo(m_root).fileName();
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("dd-MM-yyyy HHmm"));
    m_zipPath = QDir::cleanPath(m_dest + QStringLiteral("/%1 - backup %2.zip").arg(projectName, stamp));

    // Grava com outro nome e só renomeia no fim: backup pela metade (app fechado,
    // pendrive arrancado) nunca fica parecendo um .zip bom.
    m_part.setFileName(m_zipPath + QStringLiteral(".part"));
    if (!m_part.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(tr("Não foi possível gravar o arquivo de backup em: %1").arg(m_zipPath));
        return;
    }
    m_zip->setDevice(&m_part);
    m_timer->start();
}

void Job::cancel()
{
    if (m_finished) return;
    finishWith(false, QString());
}

// Tudo na thread da janela, em fatias curtas, e não numa thread separada: ler um
// arquivo enquanto o salvamento automático grava nele faz a gravação falhar no
// Windows. Assim as duas coisas nunca acontecem ao mesmo tempo.
void Job::processSlice()
{
    const QDir root(m_root);
    QElapsedTimer slice;
    slice.start();
    while (m_next < m_files.size() && slice.elapsed() < kSliceMs) {
        const QString filePath = m_files.at(m_next++);
        QByteArray data;
        if (!readWhole(filePath, &data)) {
            // Nunca pular em silêncio: o arquivo vai pra lista e o backup termina
            // como incompleto, dizendo o que ficou de fora.
            m_skipped.append(root.relativeFilePath(filePath));
            continue;
        }
        m_doneBytes += data.size();
        m_manifest << QStringLiteral("%1\t%2\t%3").arg(ZipWriter::checksum(data)).arg(data.size())
                          .arg(root.relativeFilePath(filePath));
        m_zip->addFile(root.relativeFilePath(filePath), data, worthCompressing(filePath));
        if (m_zip->failed()) {
            fail(tr("Não foi possível gravar o arquivo de backup em: %1").arg(m_zipPath));
            return;
        }
    }

    const int percent = m_totalBytes > 0 ? int(m_doneBytes * 100 / m_totalBytes) : 100;
    emit progress(qMin(percent, 99), m_next, int(m_files.size()));

    if (m_next >= m_files.size()) completeArchive();
}

void Job::completeArchive()
{
    m_timer->stop();
    m_zip->finish();
    const bool written = !m_zip->failed() && m_part.flush();
    m_part.close();
    if (!written) {
        fail(tr("Não foi possível gravar o arquivo de backup em: %1").arg(m_zipPath));
        return;
    }
    // Faltou arquivo: a cópia é guardada (quase tudo é melhor que nada), mas com
    // "(incompleto)" no nome, e o backup NÃO conta como feito — o lembrete
    // continua avisando até sair um backup inteiro.
    if (!m_skipped.isEmpty()) {
        const QString base = m_zipPath.chopped(4); // tira o ".zip"
        m_zipPath = base + QStringLiteral(" (%1).zip").arg(tr("incompleto"));
    }
    QFile::remove(m_zipPath); // dois backups no mesmo minuto: fica o mais novo
    if (!QFile::rename(m_part.fileName(), m_zipPath)) {
        fail(tr("Não foi possível gravar o arquivo de backup em: %1").arg(m_zipPath));
        return;
    }
    m_partHandled = true; // virou o .zip, não existe mais o que limpar

    if (!m_skipped.isEmpty()) {
        QString which = m_skipped.first();
        if (m_skipped.size() > 1)
            which = tr("%1 e mais %n arquivo(s)", nullptr, int(m_skipped.size() - 1)).arg(which);
        const QString error =
            tr("%n arquivo(s) do projeto não puderam ser lidos e ficaram de fora: %1.", nullptr, int(m_skipped.size())).arg(which)
            + QStringLiteral("\n\n")
            + tr("Feche o programa que pode estar usando o arquivo (antivírus, OneDrive, Dropbox) e faça o backup de novo. "
                 "A cópia parcial foi guardada em:\n%1").arg(m_zipPath);
        m_finished = true;
        m_timer->stop();
        emit finished(false, m_zipPath, error);
        return;
    }

    markBackupDone(m_root, m_startedAt);
    {
        const QString mp = manifestPath(m_root);
        QDir().mkpath(QFileInfo(mp).absolutePath());
        QFile mf(mp);
        if (mf.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            QTextStream ts(&mf);
            ts.setEncoding(QStringConverter::Utf8);
            ts << m_manifest.join(QLatin1Char('\n'));
        }
    }
    moveOldToTrash(m_root, m_dest, loadSettings().keep);
    finishWith(true, QString());
}

void Job::fail(const QString& error)
{
    finishWith(false, error);
}

void Job::finishWith(bool ok, const QString& error)
{
    m_finished = true;
    m_timer->stop();
    if (!ok) discardPartialFile();
    emit finished(ok, ok ? m_zipPath : QString(), error);
}

void Job::discardPartialFile()
{
    if (m_partHandled) return;
    m_partHandled = true;
    m_part.close();
    if (!m_part.fileName().isEmpty()) QFile::remove(m_part.fileName());
}

} // namespace BackupService
