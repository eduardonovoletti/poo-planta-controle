#include "repositorio_estado.hpp"

#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>

#include "arquivo_json.hpp"

using nlohmann::json;

// Formato de controlador_estado.json (versão 1):
// {
//   "versao": 1,
//   "sessao": "abc" | null,
//   "ciclo": 12 | null,
//   "comando": {"sessao": "abc", "id": 7, "ciclo_emissao": 12,
//               "atuadores": {"bomba": 100.0, "aquecedor": 0.0},
//               "situacao": "pendente" | "confirmado" | "expirado"} | null,
//   "politica": {"nome": "liga-desliga", "memoria": {"bomba": 100.0, "aquecedor": 0.0} | null} | null
// }
namespace {

constexpr int VERSAO_ESTADO = 1;

// Erro interno de formato; carregar() o transforma em aviso + estado inicial.
class ErroFormato : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

void exigirCampos(const json& objeto, std::initializer_list<const char*> campos, const std::string& onde) {
    if (!objeto.is_object()) {
        throw ErroFormato(onde + " deve ser um objeto");
    }
    if (objeto.size() != campos.size()) {
        throw ErroFormato(onde + " tem campos faltando ou extras");
    }
    for (const char* campo : campos) {
        if (!objeto.contains(campo)) {
            throw ErroFormato(onde + " sem o campo " + campo);
        }
    }
}

std::string texto(const json& valor, const std::string& nome) {
    if (!valor.is_string()) {
        throw ErroFormato(nome + " deve ser texto");
    }
    return valor.get<std::string>();
}

long long inteiro(const json& valor, const std::string& nome) {
    if (!valor.is_number_integer()) {
        throw ErroFormato(nome + " deve ser inteiro");
    }
    return valor.get<long long>();
}

double numero(const json& valor, const std::string& nome) {
    if (!valor.is_number()) {
        throw ErroFormato(nome + " deve ser numero");
    }
    return valor.get<double>();
}

Atuacao lerAtuacao(const json& valor, const std::string& nome) {
    exigirCampos(valor, {"bomba", "aquecedor"}, nome);
    return Atuacao(numero(valor.at("bomba"), nome + ".bomba"), numero(valor.at("aquecedor"), nome + ".aquecedor"));
}

json atuacaoParaJson(const Atuacao& atuacao) {
    return {{"bomba", atuacao.bomba()}, {"aquecedor", atuacao.aquecedor()}};
}

EstadoControlador converter(const json& documento) {
    exigirCampos(documento, {"versao", "sessao", "ciclo", "comando", "politica"}, "estado");
    if (inteiro(documento.at("versao"), "versao") != VERSAO_ESTADO) {
        throw ErroFormato("versao do estado desconhecida");
    }

    EstadoControlador estado;
    if (!documento.at("sessao").is_null()) {
        estado.sessao = texto(documento.at("sessao"), "sessao");
    }
    if (!documento.at("ciclo").is_null()) {
        estado.ciclo = inteiro(documento.at("ciclo"), "ciclo");
    }
    if (estado.sessao.has_value() != estado.ciclo.has_value()) {
        throw ErroFormato("sessao e ciclo devem estar ambos preenchidos ou ambos nulos");
    }
    if (estado.sessao && (estado.sessao->empty() || *estado.ciclo < 1)) {
        throw ErroFormato("sessao vazia ou ciclo menor que 1");
    }

    const json& comando = documento.at("comando");
    if (!comando.is_null()) {
        exigirCampos(comando, {"sessao", "id", "ciclo_emissao", "atuadores", "situacao"}, "comando");
        estado.comando = ComandoAtuacao(texto(comando.at("sessao"), "comando.sessao"),
                                        inteiro(comando.at("id"), "comando.id"),
                                        inteiro(comando.at("ciclo_emissao"), "comando.ciclo_emissao"),
                                        lerAtuacao(comando.at("atuadores"), "comando.atuadores"),
                                        ComandoAtuacao::situacaoDoTexto(texto(comando.at("situacao"), "comando.situacao")));
    }

    const json& politica = documento.at("politica");
    if (!politica.is_null()) {
        exigirCampos(politica, {"nome", "memoria"}, "politica");
        estado.politica = texto(politica.at("nome"), "politica.nome");
        if (!politica.at("memoria").is_null()) {
            estado.memoriaPolitica = lerAtuacao(politica.at("memoria"), "politica.memoria");
        }
    }
    return estado;
}

}  // namespace

RepositorioEstado::RepositorioEstado(std::filesystem::path arquivo) : arquivo_(std::move(arquivo)) {}

EstadoControlador RepositorioEstado::carregar() {
    aviso_.reset();
    std::error_code erroSistema;
    if (!std::filesystem::exists(arquivo_, erroSistema)) {
        return {};
    }
    try {
        return converter(ArquivoJson::ler(arquivo_));
    } catch (const ErroArquivoJson& erro) {
        aviso_ = std::string("estado ilegivel: ") + erro.what();
    } catch (const ErroFormato& erro) {
        aviso_ = std::string("estado invalido: ") + erro.what();
    } catch (const std::invalid_argument& erro) {  // Atuacao, ComandoAtuacao ou situação inválidos
        aviso_ = std::string("estado invalido: ") + erro.what();
    }
    return {};
}

void RepositorioEstado::salvar(const EstadoControlador& estado) const {
    json comando = nullptr;
    if (estado.comando) {
        comando = {{"sessao", estado.comando->sessao()},
                   {"id", estado.comando->id()},
                   {"ciclo_emissao", estado.comando->cicloEmissao()},
                   {"atuadores", atuacaoParaJson(estado.comando->atuacao())},
                   {"situacao", ComandoAtuacao::textoSituacao(estado.comando->situacao())}};
    }
    json politica = nullptr;
    if (estado.politica) {
        politica = {{"nome", *estado.politica},
                    {"memoria", estado.memoriaPolitica ? atuacaoParaJson(*estado.memoriaPolitica) : json(nullptr)}};
    }
    const json documento = {{"versao", VERSAO_ESTADO},
                            {"sessao", estado.sessao ? json(*estado.sessao) : json(nullptr)},
                            {"ciclo", estado.ciclo ? json(*estado.ciclo) : json(nullptr)},
                            {"comando", comando},
                            {"politica", politica}};
    ArquivoJson::gravarAtomico(arquivo_, documento);
}
