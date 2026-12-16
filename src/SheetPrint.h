#pragma once

// A ficha (personagem, cenário, objeto) montada como página, nas cinco formas
// da tela (Dossiê, Infobox, Prontuário, Revista, Abas), pra exportar em PDF,
// DOCX e ODT. Tudo é tabela de QTextDocument: o PDF imprime direto, o ODT sai
// pelo escritor do Qt e o DOCX pelo do Exporter, que sabe escrever tabela.
// Pedido do Pe (15/12/2026): "se ficasse igualzinho do app na exportação, era
// legal pra caralho". O EPUB fica com a lista corrida de antes.

#include "ProjectModel.h"

#include <QString>
#include <QStringList>
#include <functional>

class QTextDocument;

namespace SheetPrint {

struct Source {
    CharacterSheet sheet;
    QString type;       // character | setting | object
    QString name;
    QString aliases;    // já juntos com ", "
    QString role;       // como a ficha mostra (já em maiúsculas)
    QString photo;      // data URL; vazio = sem foto
    QString layout;     // dossie | infobox | prontuario | revista | abas
    QString family;     // fonte do texto (a do editor)
};

// Monta a ficha em doc, numa folha de widthPx de largura útil (a régua de
// 96 dpi). Campo vazio não sai: nem o rótulo.
void build(QTextDocument& doc, const Source& src, qreal widthPx);

// O ODT da ficha. O escritor de ODF do Qt não serve pra tabela: cada
// parágrafo de uma célula vira uma célula nova, e fundo e fios somem. Este
// escreve o content.xml direto (A4, margem de 1 polegada, como os outros).
// fontFiles: os arquivos de uma família que vem com o app, pra embutir
// (vazio = fonte do sistema, vai só o nome).
QByteArray toOdt(const QTextDocument& doc, const QString& title,
                 const std::function<QStringList(const QString&)>& fontFiles = {});

} // namespace SheetPrint
