#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>

#include "vendor/nlohmann/json.hpp"

// Erro de leitura ou interpretação de um arquivo JSON do projeto.
// Esconde as exceções da biblioteca nlohmann/json do restante do código.
class ErroArquivoJson : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Fronteira com o sistema de arquivos para documentos JSON.
class ArquivoJson {
public:
    // Lê e interpreta o arquivo. Lança ErroArquivoJson se o arquivo não existir,
    // não puder ser aberto ou não contiver um JSON válido.
    static nlohmann::json ler(const std::filesystem::path& caminho);

    // Publica o documento inteiro de uma vez:
    // 1. grava em um arquivo temporário na MESMA pasta do destino;
    // 2. fecha e confere que a escrita terminou sem erro;
    // 3. substitui o destino com rename, que é atômico no mesmo sistema de arquivos.
    // Um leitor vê o documento anterior completo ou o novo completo, nunca um pedaço.
    // Em caso de falha, o destino anterior fica intacto, o temporário é removido
    // e é lançado ErroArquivoJson. Não protege contra queda de energia (sem fsync).
    static void gravarAtomico(const std::filesystem::path& caminho, const nlohmann::json& documento);
};
