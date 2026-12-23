#pragma once

#include <QString>

// Endereço das imagens do texto, na fronteira com o disco.
//
// Na memória (editor, cache, exportação) a imagem é sempre um file:/// com o
// caminho completo, que é o que o motor de texto e o resto do app sabem abrir.
// No arquivo .html do projeto, a imagem que mora dentro da pasta do projeto é
// gravada relativa a ela ("imagens/foto.jpg"): assim o projeto pode mudar de
// lugar (outro PC, a nuvem, o celular) sem perder nenhuma imagem.
namespace ProjectImages {

// Pasta onde as imagens do projeto ficam guardadas.
QString imagesDir(const QString& projectRoot);

// Raiz do projeto que contém este arquivo (a pasta com o project.mira.json),
// ou vazio se o arquivo não está dentro de um projeto.
QString projectRootFor(const QString& absoluteFilePath);

// Memória -> disco: file:/// de dentro do projeto vira caminho relativo.
QString toStorage(const QString& html, const QString& projectRoot);

// Disco -> memória: caminho relativo volta a ser file:/// completo. Também
// conserta os projetos antigos: imagem de fora do projeto que ainda existe é
// copiada pra dentro dele, e imagem que sumiu porque o projeto mudou de lugar é
// procurada na pasta de imagens do projeto.
QString toDisplay(const QString& html, const QString& projectRoot);

// Copia uma imagem de fora pra pasta de imagens do projeto e devolve o caminho
// novo. Imagem que já está no projeto (ou sem projeto aberto) volta como está.
// O nome é sempre o mesmo pro mesmo arquivo de origem, então inserir a mesma
// foto duas vezes não duplica a cópia.
QString importIntoProject(const QString& imagePath, const QString& projectRoot);

} // namespace ProjectImages
