#include "TrechoStore.h"

#include "WordCounter.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QUuid>

namespace {

constexpr int kBeforeLen = 40;

QString typeName(TrechoStore::Type t)
{
    return t == TrechoStore::Type::Reescrita ? QStringLiteral("reescrita") : QStringLiteral("incerto");
}

// Texto plano do documento com as mesmas posições do QTextDocument (um
// caractere por posição; o fim de parágrafo vira '\n').
QString plainOf(QTextDocument* doc)
{
    QString s = doc->toPlainText();
    s.replace(QChar::Nbsp, QLatin1Char(' '));
    return s;
}

QString normalized(QString t)
{
    t.replace(QChar(0x2029), QLatin1Char('\n'));
    t.replace(QChar(0x2028), QLatin1Char('\n'));
    t.replace(QChar::Nbsp, QLatin1Char(' '));
    return t;
}

int commonSuffix(const QString& a, const QString& b)
{
    int n = 0;
    while (n < a.size() && n < b.size() && a.at(a.size() - 1 - n) == b.at(b.size() - 1 - n)) ++n;
    return n;
}

// Índice da cena de `pos` contando as quebras (<hr>) desde `from`.
int sceneAt(QTextDocument* doc, int from, int pos)
{
    int scene = 0;
    for (QTextBlock b = doc->findBlock(from); b.isValid() && b.position() < pos; b = b.next()) {
        if (b.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) ++scene;
    }
    return scene;
}

} // namespace

TrechoStore::TrechoStore(QObject* parent)
    : QObject(parent)
{
}

void TrechoStore::setProjectRoot(const QString& root)
{
    if (m_root == root) return;
    m_root = root;
    m_entries.clear();
}

QString TrechoStore::sidecarPath() const
{
    if (m_root.isEmpty()) return QString();
    return QDir::cleanPath(m_root + QStringLiteral("/trechos.json"));
}

bool TrechoStore::load()
{
    m_entries.clear();
    const QString path = sidecarPath();
    if (path.isEmpty()) return false;
    QFile f(path);
    if (!f.exists()) { emit changed(); return true; }
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) return false;
    for (const QJsonValue& v : doc.object().value(QStringLiteral("trechos")).toArray()) {
        const QJsonObject o = v.toObject();
        Entry e;
        e.id = o.value(QStringLiteral("id")).toString();
        e.type = o.value(QStringLiteral("type")).toString() == QLatin1String("reescrita") ? Type::Reescrita : Type::Incerto;
        e.docKey = o.value(QStringLiteral("docKey")).toString();
        e.text = o.value(QStringLiteral("text")).toString();
        e.before = o.value(QStringLiteral("before")).toString();
        e.sceneIndex = o.value(QStringLiteral("sceneIndex")).toInt(-1);
        e.createdAt = o.value(QStringLiteral("createdAt")).toVariant().toLongLong();
        e.countWords = o.value(QStringLiteral("countWords")).toBool(true);
        for (const QJsonValue& h : o.value(QStringLiteral("versions")).toArray()) e.versions << h.toString();
        e.current = o.value(QStringLiteral("current")).toInt(0);
        e.settled = o.value(QStringLiteral("settled")).toBool(false);
        e.missing = o.value(QStringLiteral("missing")).toBool(false);
        if (e.id.isEmpty() || e.docKey.isEmpty()) continue;
        if (e.type == Type::Reescrita) e.current = qBound(0, e.current, qMax(0, e.versions.size() - 1));
        m_entries.append(e);
    }
    emit changed();
    return true;
}

bool TrechoStore::save() const
{
    const QString path = sidecarPath();
    if (path.isEmpty()) return false;
    QJsonArray arr;
    for (const Entry& e : m_entries) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), e.id);
        o.insert(QStringLiteral("type"), typeName(e.type));
        o.insert(QStringLiteral("docKey"), e.docKey);
        o.insert(QStringLiteral("text"), e.text);
        if (!e.before.isEmpty()) o.insert(QStringLiteral("before"), e.before);
        if (e.sceneIndex >= 0) o.insert(QStringLiteral("sceneIndex"), e.sceneIndex);
        if (e.createdAt > 0) o.insert(QStringLiteral("createdAt"), e.createdAt);
        if (!e.countWords) o.insert(QStringLiteral("countWords"), false);
        if (e.type == Type::Reescrita) {
            o.insert(QStringLiteral("versions"), QJsonArray::fromStringList(e.versions));
            o.insert(QStringLiteral("current"), e.current);
        }
        if (e.settled) o.insert(QStringLiteral("settled"), true);
        if (e.missing) o.insert(QStringLiteral("missing"), true);
        arr.append(o);
    }
    if (arr.isEmpty() && !QFile::exists(path)) return true;   // nada marcado: não cria arquivo
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("trechos"), arr);
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

// ---------------------------------------------------------------- documento

QVector<TrechoStore::Range> TrechoStore::rangesIn(QTextDocument* doc, int from, int to)
{
    QVector<Range> out;
    if (!doc) return out;
    if (to < 0) to = doc->characterCount();
    QHash<QString, int> index;
    for (QTextBlock b = doc->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid()) continue;
            const QString id = frag.charFormat().property(TrechoIdProperty).toString();
            if (id.isEmpty()) continue;
            const int fs = frag.position(), fe = fs + frag.length();
            if (fe <= from || fs >= to) continue;
            auto hit = index.constFind(id);
            if (hit == index.constEnd()) {
                index.insert(id, out.size());
                const QVariant v = frag.charFormat().property(TrechoVersionProperty);
                out.append({ id, fs, fe, v.isValid() ? v.toInt() : -1 });
            } else {
                Range& r = out[hit.value()];
                r.from = qMin(r.from, fs);
                r.to = qMax(r.to, fe);
            }
        }
    }
    return out;
}

QString TrechoStore::idAt(QTextDocument* doc, int position)
{
    if (!doc) return QString();
    const QTextBlock b = doc->findBlock(position);
    if (!b.isValid()) return QString();
    for (auto it = b.begin(); !it.atEnd(); ++it) {
        const QTextFragment frag = it.fragment();
        if (!frag.isValid()) continue;
        if (position >= frag.position() && position < frag.position() + frag.length())
            return frag.charFormat().property(TrechoIdProperty).toString();
    }
    return QString();
}

void TrechoStore::markRange(QTextDocument* doc, int from, int to, const QString& id, int version)
{
    if (!doc || to <= from) return;
    QTextCursor c(doc);
    c.setPosition(from);
    c.setPosition(to, QTextCursor::KeepAnchor);
    QTextCharFormat f;
    f.setProperty(TrechoIdProperty, id);
    if (version >= 0) f.setProperty(TrechoVersionProperty, version);
    c.mergeCharFormat(f);
}

void TrechoStore::clearMark(QTextDocument* doc, const QString& id)
{
    if (!doc || id.isEmpty()) return;
    // Cada fragmento tem um formato só (itálico, negrito...): limpa a marca
    // fragmento por fragmento, sem mexer no resto do formato.
    struct Span { int from; int to; QTextCharFormat fmt; };
    QVector<Span> spans;
    for (QTextBlock b = doc->firstBlock(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (frag.isValid() && frag.charFormat().property(TrechoIdProperty).toString() == id)
                spans.append({ frag.position(), frag.position() + frag.length(), frag.charFormat() });
        }
    }
    if (spans.isEmpty()) return;
    QTextCursor c(doc);
    c.beginEditBlock();
    for (Span& s : spans) {
        QTextCursor seg(doc);
        seg.setPosition(s.from);
        seg.setPosition(s.to, QTextCursor::KeepAnchor);
        s.fmt.clearProperty(TrechoIdProperty);
        s.fmt.clearProperty(TrechoVersionProperty);
        seg.setCharFormat(s.fmt);
    }
    c.endEditBlock();
}

bool TrechoStore::stripInherited(QTextDocument* doc, int from, int to)
{
    if (!doc) return false;
    const int last = doc->characterCount() - 1;
    if (last <= 0) return false;
    from = qBound(0, from, last);
    to = qBound(0, to, last);
    if (to <= from) return false;
    QTextCursor c(doc);
    c.setPosition(from);
    c.setPosition(to, QTextCursor::KeepAnchor);
    QTextCharFormat fmt = c.charFormat();
    const QString id = fmt.property(TrechoIdProperty).toString();
    if (id.isEmpty()) return false;
    if (to < last && idAt(doc, to) == id) return false;   // digitou no meio: o trecho cresce
    fmt.clearProperty(TrechoIdProperty);
    fmt.clearProperty(TrechoVersionProperty);
    c.setCharFormat(fmt);
    return true;
}

void TrechoStore::applyToDocument(const QString& docKey, QTextDocument* doc, int from, int to, int sceneIndex)
{
    if (!doc || docKey.isEmpty()) return;
    const QString plain = plainOf(doc);
    if (to < 0 || to > plain.size()) to = plain.size();
    from = qBound(0, from, to);

    QVector<Entry*> want;
    for (Entry& e : m_entries) {
        if (e.settled || e.docKey != docKey || e.text.isEmpty()) continue;
        if (sceneIndex >= 0 && e.sceneIndex >= 0 && e.sceneIndex != sceneIndex) continue;
        want.append(&e);
    }
    if (want.isEmpty()) return;

    // Quem já está marcado (reaplicar não duplica).
    QSet<QString> present;
    for (const Range& r : rangesIn(doc, from, to)) present.insert(r.id);

    // Recém-carregado (pilha do Ctrl+Z vazia): a marca não vira passo do
    // Ctrl+Z. Com histórico, desligar o undo apagaria a pilha: aí marca normal.
    const bool undo = doc->isUndoRedoEnabled();
    const bool quiet = undo && doc->availableUndoSteps() == 0;
    if (quiet) doc->setUndoRedoEnabled(false);
    QVector<QPair<int, int>> taken;
    for (Entry* e : std::as_const(want)) {
        if (present.contains(e->id)) continue;
        const QString needle = e->text;
        int best = -1, bestScore = -1;
        for (int at = plain.indexOf(needle, from); at >= 0 && at + needle.size() <= to;
             at = plain.indexOf(needle, at + 1)) {
            bool overlaps = false;
            for (const auto& t : std::as_const(taken))
                if (at < t.second && at + needle.size() > t.first) { overlaps = true; break; }
            if (overlaps) continue;
            const int score = commonSuffix(e->before, plain.mid(qMax(from, at - kBeforeLen), at - qMax(from, at - kBeforeLen)));
            if (score > bestScore) { best = at; bestScore = score; }
        }
        if (best < 0) continue;
        markRange(doc, best, best + needle.size(), e->id, e->type == Type::Reescrita ? e->current : -1);
        taken.append({ best, best + needle.size() });
        e->missing = false;
    }
    if (quiet) doc->setUndoRedoEnabled(true);
}

void TrechoStore::captureFromDocument(const QString& docKey, QTextDocument* doc, int from, int to,
                                      int sceneIndex, bool wholeChapter)
{
    if (!doc || docKey.isEmpty()) return;
    const QString plain = plainOf(doc);
    if (to < 0 || to > plain.size()) to = plain.size();
    from = qBound(0, from, to);
    bool dirty = false;
    QSet<QString> seen;
    for (const Range& r : rangesIn(doc, from, to)) {
        Entry* e = findMutable(r.id);
        if (!e || e->docKey != docKey) continue;
        seen.insert(r.id);
        const QString text = plain.mid(r.from, r.to - r.from);
        const int b0 = qMax(from, r.from - kBeforeLen);
        const QString before = plain.mid(b0, r.from - b0);
        const int scene = sceneIndex >= 0 ? sceneIndex : sceneAt(doc, from, r.from);
        if (text != e->text || before != e->before || scene != e->sceneIndex || e->missing || e->settled) {
            e->text = text;
            e->before = before;
            e->sceneIndex = scene;
            e->missing = false;
            // A marca só some quando o trecho é decidido; se ela está no texto,
            // foi um Ctrl+Z que desfez a decisão.
            e->settled = false;
            dirty = true;
        }
        if (e->type == Type::Reescrita && r.version >= 0 && r.version < e->versions.size() && r.version != e->current) {
            e->current = r.version;
            dirty = true;
        }
        if (e->type == Type::Reescrita && e->current >= 0 && e->current < e->versions.size()) {
            QTextCursor c(doc);
            c.setPosition(r.from);
            c.setPosition(r.to, QTextCursor::KeepAnchor);
            const QString html = QTextDocumentFragment(c).toHtml();
            if (html != e->versions.at(e->current)) { e->versions[e->current] = html; dirty = true; }
        }
    }
    for (Entry& e : m_entries) {
        if (e.settled || e.docKey != docKey || seen.contains(e.id) || e.missing) continue;
        const bool inView = wholeChapter || (sceneIndex >= 0 && e.sceneIndex == sceneIndex);
        if (!inView) continue;
        e.missing = true;   // o texto foi apagado (Ctrl+Z traz de volta e ele reaparece)
        dirty = true;
    }
    if (dirty) { save(); emit changed(); }
}

QString TrechoStore::addFromSelection(const QString& docKey, QTextCursor& cursor, Type type, int sceneIndex)
{
    if (!cursor.hasSelection() || docKey.isEmpty()) return QString();
    QTextDocument* doc = cursor.document();
    const int from = cursor.selectionStart(), to = cursor.selectionEnd();
    // Um trecho não entra dentro de outro: limpa marcas antigas no meio.
    for (const Range& r : rangesIn(doc, from, to))
        if (r.from >= from && r.to <= to) { settle(r.id); clearMark(doc, r.id); }

    Entry e;
    e.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    e.type = type;
    e.docKey = docKey;
    e.text = normalized(cursor.selectedText());
    const QString plain = plainOf(doc);
    const int b0 = qMax(0, from - kBeforeLen);
    e.before = plain.mid(b0, from - b0);
    e.sceneIndex = sceneIndex;
    e.createdAt = QDateTime::currentMSecsSinceEpoch();
    if (type == Type::Reescrita) {
        const QString html = QTextDocumentFragment(cursor).toHtml();
        e.versions = { html, html };
        e.current = 1;
    }
    markRange(doc, from, to, e.id, type == Type::Reescrita ? e.current : -1);
    m_entries.append(e);
    save();
    emit changed();
    return e.id;
}

// ---------------------------------------------------------------- consulta

const TrechoStore::Entry* TrechoStore::find(const QString& id) const
{
    for (const Entry& e : m_entries) if (e.id == id) return &e;
    return nullptr;
}

TrechoStore::Entry* TrechoStore::findMutable(const QString& id)
{
    for (Entry& e : m_entries) if (e.id == id) return &e;
    return nullptr;
}

QVector<TrechoStore::Entry> TrechoStore::visibleEntries() const
{
    QVector<Entry> out;
    for (const Entry& e : m_entries) if (!e.settled && !e.missing) out.append(e);
    return out;
}

bool TrechoStore::hasEntriesFor(const QString& docKey) const
{
    for (const Entry& e : m_entries) if (!e.settled && e.docKey == docKey) return true;
    return false;
}

void TrechoStore::setCountWords(const QString& id, bool count)
{
    Entry* e = findMutable(id);
    if (!e || e->countWords == count) return;
    e->countWords = count;
    save();
    emit changed();
}

void TrechoStore::settle(const QString& id)
{
    Entry* e = findMutable(id);
    if (!e || e->settled) return;
    e->settled = true;
    save();
    emit changed();
}

void TrechoStore::touch(const QString& id)
{
    Q_UNUSED(id);
    save();
    emit changed();
}

int TrechoStore::excludedWords(const QString& chapterId, int sceneIndex) const
{
    int n = 0;
    for (const Entry& e : m_entries) {
        if (e.settled || e.missing || e.countWords || e.type != Type::Incerto) continue;
        if (chapterIdOfKey(e.docKey) != chapterId) continue;
        if (sceneIndex >= 0 && e.sceneIndex != sceneIndex) continue;
        n += WordCounter::countWordsInPlain(e.text);
    }
    return n;
}

QString TrechoStore::chapterIdOfKey(const QString& docKey)
{
    if (!docKey.startsWith(QStringLiteral("ch:"))) return QString();
    const int second = docKey.indexOf(QLatin1Char(':'), 3);
    return second > 0 ? docKey.mid(second + 1) : QString();
}
