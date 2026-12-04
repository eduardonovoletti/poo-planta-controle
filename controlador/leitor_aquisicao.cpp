#include "leitor_aquisicao.hpp"

#include <optional>
#include <set>
#include <string>
#include <vector>

#include "arquivo_json.hpp"

using nlohmann::json;

namespace {

// Exige que o objeto tenha exatamente as chaves esperadas, nem mais nem menos.
void exigirChaves(const json& objeto, const std::set<std::string>& esperadas,
                  const std::string& onde) {
    if (!objeto.is_object()) {
        throw ErroAquisicao(onde + " deve ser um objeto JSON");
    }
    for (const std::string& chave : esperadas) {
        if (!objeto.contains(chave)) {
            throw ErroAquisicao(onde + ": falta o campo '" + chave + "'");
        }
    }
    for (const auto& item : objeto.items()) {
        if (esperadas.count(item.key()) == 0) {
            throw ErroAquisicao(onde + ": campo nao previsto no contrato '" + item.key() + "'");
        }
    }
}

// Em nlohmann/json, is_number_integer() é falso para booleanos, textos e 3.0.
long long inteiro(const json& valor, const std::string& nome) {
    if (!valor.is_number_integer()) {
        throw ErroAquisicao("campo '" + nome + "' deve ser inteiro");
    }
    return valor.get<long long>();
}

// is_number() é falso para booleanos e textos como "48.5".
double numero(const json& valor, const std::string& nome) {
    if (!valor.is_number()) {
        throw ErroAquisicao("campo '" + nome + "' deve ser numero");
    }
    return valor.get<double>();
}

std::string texto(const json& valor, const std::string& nome) {
    if (!valor.is_string()) {
        throw ErroAquisicao("campo '" + nome + "' deve ser texto");
    }
    return valor.get<std::string>();
}

std::optional<std::string> textoOuNulo(const json& valor, const std::string& nome) {
    if (valor.is_null()) {
        return std::nullopt;
    }
    return texto(valor, nome);
}

Medicao converterLeitura(const json& leitura) {
    exigirChaves(leitura, {"tag", "tipo", "valor", "unidade", "status"}, "leitura");
    return Medicao(texto(leitura["tag"], "tag"), texto(leitura["tipo"], "tipo"),
                   numero(leitura["valor"], "valor"), texto(leitura["unidade"], "unidade"),
                   texto(leitura["status"], "status"));
}

}  // namespace

Aquisicao LeitorAquisicao::converter(const json& documento) {
    try {
        exigirChaves(documento,
                     {"versao", "sessao", "ciclo", "timestamp", "leituras", "atuadores",
                      "ultimo_comando", "erro_comando", "motivo_seguro"},
                     "planta.json");

        const json& leituras = documento["leituras"];
        if (!leituras.is_array()) {
            throw ErroAquisicao("campo 'leituras' deve ser uma lista");
        }
        std::vector<Medicao> medicoes;
        for (const json& leitura : leituras) {
            medicoes.push_back(converterLeitura(leitura));
        }

        const json& atuadores = documento["atuadores"];
        exigirChaves(atuadores, {"bomba", "aquecedor"}, "atuadores");

        const long long versao = inteiro(documento["versao"], "versao");
        if (versao != 1) {
            throw ErroAquisicao("versao do contrato nao suportada: " + std::to_string(versao));
        }

        return Aquisicao(1, texto(documento["sessao"], "sessao"),
                         inteiro(documento["ciclo"], "ciclo"),
                         texto(documento["timestamp"], "timestamp"), std::move(medicoes),
                         Atuacao(numero(atuadores["bomba"], "bomba"),
                                 numero(atuadores["aquecedor"], "aquecedor")),
                         inteiro(documento["ultimo_comando"], "ultimo_comando"),
                         textoOuNulo(documento["erro_comando"], "erro_comando"),
                         textoOuNulo(documento["motivo_seguro"], "motivo_seguro"));
    } catch (const ErroAquisicao&) {
        throw;
    } catch (const std::exception& erro) {
        // Regras de valor de Medicao, Atuacao e Aquisicao (std::invalid_argument)
        // e qualquer erro da biblioteca viram o mesmo tipo de erro de aquisição.
        throw ErroAquisicao(std::string("aquisicao invalida: ") + erro.what());
    }
}

Aquisicao LeitorAquisicao::ler(const std::filesystem::path& caminho) {
    try {
        return converter(ArquivoJson::ler(caminho));
    } catch (const ErroArquivoJson& erro) {
        throw ErroAquisicao(erro.what());
    }
}
