#include "ProjectImages.h"

#include "ProjectStorage.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QUrl>

namespace ProjectImages {

namespace {

constexpr Qt::CaseSensitivity kPathCase =
#ifdef Q_OS_WIN
    Qt::CaseInsensitive;
#else
    Qt::CaseSensitive;
#endif

const QString kImagesFolder = QStringLiteral("imagens");

QString clean(const QString& p) { return QDir::cleanPath(QDir::fromNativeSeparators(p)); }

// Caminho relativo à raiz, se `path` estiver dentro dela; vazio se não.
QString relativeInside(const QString& path, const QString& root) {
    const QString r = clean(root);
    const QString p = clean(path);
    if (r.isEmpty() || p.size() <= r.size() + 1) return QString();
    if (!p.startsWith(r, kPathCase) || p.at(r.size()) != QLatin1Char('/')) return QString();
    return p.mid(r.size() + 1);
}

// Endereço sem esquema nem barra no começo = relativo à raiz do projeto.
// (data:, qrc:, http:, file: e C:/ têm dois-pontos e ficam de fora.)
bool isProjectRelative(const QString& v) {
    if (v.isEmpty() || v.contains(QLatin1Char(':'))) return false;
    return !v.startsWith(QLatin1Char('/')) && !v.startsWith(QLatin1Char('\\'));
}

QString unescapeAttr(QString v) {
    v.replace(QLatin1String("&quot;"), QLatin1String("\""));
    v.replace(QLatin1String("&#39;"), QLatin1String("'"));
    v.replace(QLatin1String("&lt;"), QLatin1String("<"));
    v.replace(QLatin1String("&gt;"), QLatin1String(">"));
    v.replace(QLatin1String("&amp;"), QLatin1String("&"));
    return v;
}

// Só o src das tags <img>: o resto do HTML passa intocado.
const QRegularExpression& imgSrcRe() {
    static const QRegularExpression re(QStringLiteral(R"((<img\b[^>]*?\bsrc=")([^"]*)("))"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re;
}

template <typename F>
QString rewriteSrcs(const QString& html, F&& fn) {
    if (!html.contains(QLatin1String("<img"), Qt::CaseInsensitive)) return html;
    QString out;
    out.reserve(html.size());
    qsizetype last = 0;
    auto it = imgSrcRe().globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString value = unescapeAttr(m.captured(2));
        const QString next = fn(value);
        out.append(QStringView(html).mid(last, m.capturedStart(2) - last));
        out.append(next == value ? m.captured(2) : next.toHtmlEscaped());
        last = m.capturedEnd(2);
    }
    out.append(QStringView(html).mid(last));
    return out;
}

} // namespace

QString imagesDir(const QString& projectRoot) {
    return clean(projectRoot) + QLatin1Char('/') + kImagesFolder;
}

QString projectRootFor(const QString& absoluteFilePath) {
    static QMutex mutex;
    static QHash<QString, QString> cache;   // pasta do arquivo -> raiz ("" = fora de projeto)

    const QString dir = QFileInfo(clean(absoluteFilePath)).absolutePath();
    {
        QMutexLocker lock(&mutex);
        const auto hit = cache.constFind(dir);
        if (hit != cache.constEnd()) return hit.value();
    }
    // O .html mais fundo do projeto fica a 5 pastas da raiz
    // (content/manuscripts/ms_x/chapters/...); 8 dá folga sem varrer o disco.
    QString root;
    QDir d(dir);
    for (int depth = 0; depth < 8; ++depth) {
        if (QFileInfo::exists(ProjectStorage::indexPath(d.absolutePath()))) {
            root = clean(d.absolutePath());
            break;
        }
        if (!d.cdUp()) break;
    }
    // Só guarda o que achou: pasta que ainda não é projeto pode virar um.
    if (!root.isEmpty()) {
        QMutexLocker lock(&mutex);
        cache.insert(dir, root);
    }
    return root;
}

QString toStorage(const QString& html, const QString& projectRoot) {
    if (projectRoot.isEmpty()) return html;
    return rewriteSrcs(html, [&](const QString& v) -> QString {
        const QUrl url(v);
        if (!url.isLocalFile()) return v;
        const QString rel = relativeInside(url.toLocalFile(), projectRoot);
        return rel.isEmpty() ? v : rel;
    });
}

QString toDisplay(const QString& html, const QString& projectRoot) {
    if (projectRoot.isEmpty()) return html;
    return rewriteSrcs(html, [&](const QString& v) -> QString {
        if (isProjectRelative(v))
            return QUrl::fromLocalFile(clean(projectRoot) + QLatin1Char('/') + v).toString();

        const QUrl url(v);
        if (!url.isLocalFile()) return v;
        const QString path = clean(url.toLocalFile());
        if (!relativeInside(path, projectRoot).isEmpty()) return v;   // já é do projeto

        if (QFileInfo::exists(path)) {
            // Projeto antigo: a foto ficou fora. Traz pra dentro.
            const QString copied = importIntoProject(path, projectRoot);
            return copied == path ? v : QUrl::fromLocalFile(copied).toString();
        }
        // Sumiu: o projeto provavelmente mudou de lugar com as imagens dentro.
        const QString marker = QLatin1Char('/') + kImagesFolder + QLatin1Char('/');
        const qsizetype at = path.lastIndexOf(marker, -1, Qt::CaseInsensitive);
        if (at >= 0) {
            const QString candidate = imagesDir(projectRoot) + QLatin1Char('/') + path.mid(at + marker.size());
            if (QFileInfo::exists(candidate)) return QUrl::fromLocalFile(candidate).toString();
        }
        return v;   // não achou: deixa o endereço como estava, sem perder nada
    });
}

QString importIntoProject(const QString& imagePath, const QString& projectRoot) {
    if (projectRoot.isEmpty() || imagePath.isEmpty()) return imagePath;
    const QString src = clean(imagePath);
    if (!relativeInside(src, projectRoot).isEmpty()) return imagePath;

    const QFileInfo info(src);
    QString stem = info.completeBaseName();
    stem.replace(QRegularExpression(QStringLiteral(R"([\\/:*?"<>|#%&]+)")), QStringLiteral("-"));
    if (stem.isEmpty()) stem = QStringLiteral("imagem");
    const QString key = (kPathCase == Qt::CaseInsensitive ? src.toLower() : src);
    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Md5).toHex().left(8));
    const QString suffix = info.suffix().toLower();
    const QString target = imagesDir(projectRoot) + QLatin1Char('/') + stem + QLatin1Char('-') + hash
        + (suffix.isEmpty() ? QString() : QLatin1Char('.') + suffix);

    if (QFileInfo::exists(target)) return target;
    QFile in(src);
    if (!in.open(QIODevice::ReadOnly)) return imagePath;
    const QByteArray bytes = in.readAll();
    if (bytes.isEmpty() || !ProjectStorage::writeBinary(target, bytes)) return imagePath;
    return target;
}

} // namespace ProjectImages
