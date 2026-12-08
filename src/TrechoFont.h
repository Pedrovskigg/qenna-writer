#pragma once

// Fonte de trecho: um pedaço do texto com fonte escolhida pela pessoa (a
// carta, a mensagem de celular, a epígrafe), diferente da fonte do projeto.
//
// A marca precisa sobreviver ao HTML em que o capítulo é salvo, e propriedade
// própria do QTextFormat não sobrevive ao toHtml(). Por isso a marca é uma
// segunda família, que não existe em máquina nenhuma, na lista de famílias:
//   <span style="font-family:'Courier Prime','qenna-trecho';">
// O Qt desenha com a primeira, salva e lê as duas (testado em 08/12/2026).
//
// O que NÃO tem a marca segue a fonte do projeto: texto colado do Word ou de
// um site continua sendo trazido pra fonte do livro, como sempre foi.

#include <QHash>
#include <QString>
#include <QStringList>
#include <QTextCharFormat>
#include <QVariant>

namespace TrechoFont {

inline QString marker() { return QStringLiteral("qenna-trecho"); }

inline bool isTrecho(const QTextCharFormat& f)
{
    if (!f.hasProperty(QTextFormat::FontFamilies)) return false;
    const QStringList fams = f.fontFamilies().toStringList();
    return fams.size() >= 2 && fams.contains(marker());
}

// A família escolhida pro trecho; vazio quando o formato segue o projeto.
inline QString familyOf(const QTextCharFormat& f)
{
    if (!isTrecho(f)) return QString();
    const QStringList fams = f.fontFamilies().toStringList();
    return fams.first() == marker() ? QString() : fams.first();
}

inline QStringList familiesFor(const QString& family)
{
    return { family, marker() };
}

// Arquivos das fontes que vêm com o app (assets/fonts), por família, em
// minúsculas. O main.cpp preenche ao carregar; o EPUB usa pra levar junto a
// fonte de um trecho (licença OFL, pode embutir). Fonte do sistema não entra.
inline QHash<QString, QStringList>& appFontFiles()
{
    static QHash<QString, QStringList> files;
    return files;
}

} // namespace TrechoFont
