#include "arquivo_json.hpp"

#include <fstream>
#include <sstream>
#include <system_error>

#include <unistd.h>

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

void ArquivoJson::gravarAtomico(const std::filesystem::path& caminho, const nlohmann::json& documento) {
    // O número do processo no nome evita que dois processos usem o mesmo temporário.
    std::filesystem::path temporario = caminho;
    temporario += ".tmp." + std::to_string(::getpid());

    // dump() pode lançar se houver texto que não é UTF-8; serializamos antes de criar o arquivo.
    std::string conteudo;
    try {
        conteudo = documento.dump();
    } catch (const nlohmann::json::exception& erro) {
        throw ErroArquivoJson("documento nao serializavel para " + caminho.string() + ": " + erro.what());
    }

    {
        std::ofstream saida(temporario, std::ios::binary | std::ios::trunc);
        saida << conteudo;
        saida.close();
        if (!saida) {
            std::error_code ignorado;
            std::filesystem::remove(temporario, ignorado);
            throw ErroArquivoJson("falha ao escrever " + temporario.string());
        }
    }

    std::error_code erroRenomear;
    std::filesystem::rename(temporario, caminho, erroRenomear);
    if (erroRenomear) {
        std::error_code ignorado;
        std::filesystem::remove(temporario, ignorado);
        throw ErroArquivoJson("falha ao publicar " + caminho.string() + ": " + erroRenomear.message());
    }
}
