#include "arquivo_json.hpp"

#include <fstream>
#include <sstream>

nlohmann::json ArquivoJson::ler(const std::filesystem::path& caminho) {
    std::ifstream arquivo(caminho, std::ios::binary);
    if (!arquivo) {
        throw ErroArquivoJson("arquivo ausente ou ilegivel: " + caminho.string());
    }
    std::ostringstream conteudo;
    conteudo << arquivo.rdbuf();
    try {
        return nlohmann::json::parse(conteudo.str());
    } catch (const nlohmann::json::parse_error& erro) {
        throw ErroArquivoJson("JSON invalido em " + caminho.string() + ": " + erro.what());
    }
}
