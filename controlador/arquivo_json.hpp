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
// Nesta etapa só lê; a gravação atômica será acrescentada junto com a telemetria.
class ArquivoJson {
public:
    // Lê e interpreta o arquivo. Lança ErroArquivoJson se o arquivo não existir,
    // não puder ser aberto ou não contiver um JSON válido.
    static nlohmann::json ler(const std::filesystem::path& caminho);
};
