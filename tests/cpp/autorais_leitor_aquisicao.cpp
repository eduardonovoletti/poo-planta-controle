// Testes autorais de LeitorAquisicao e ArquivoJson::ler.
// Usa um diretório temporário próprio, apagado ao final.

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

#include "leitor_aquisicao.hpp"

using nlohmann::json;
namespace fs = std::filesystem;

namespace {

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

void verificarRecusa(const std::function<void()>& acao, const std::string& caso) {
    try {
        acao();
    } catch (const ErroAquisicao&) {
        return;
    }
    throw std::runtime_error("deveria recusar com ErroAquisicao: " + caso);
}

// Documento no formato exato gerado pela planta (planta.simulador --passos 3 --seed 7).
json documentoValido() {
    return json::parse(R"({
        "versao": 1, "sessao": "124d7959", "ciclo": 3, "timestamp": "2026-12-03T21:18:19Z",
        "leituras": [
            {"tag": "LT-01", "tipo": "nivel", "valor": 47.004, "unidade": "%", "status": "operando"},
            {"tag": "TT-01", "tipo": "temperatura", "valor": 24.25, "unidade": "C", "status": "operando"}
        ],
        "atuadores": {"bomba": 0.0, "aquecedor": 0.0},
        "ultimo_comando": 0, "erro_comando": "arquivo de comando ausente",
        "motivo_seguro": "sem_arquivo"
    })");
}

class DiretorioTemporario {
public:
    DiretorioTemporario() {
        const auto marca = std::chrono::steady_clock::now().time_since_epoch().count();
        caminho_ = fs::temp_directory_path() / ("autorais_leitor_" + std::to_string(marca));
        fs::create_directories(caminho_);
    }
    ~DiretorioTemporario() {
        std::error_code ignorado;
        fs::remove_all(caminho_, ignorado);
    }
    fs::path escrever(const std::string& nome, const std::string& conteudo) const {
        const fs::path arquivo = caminho_ / nome;
        std::ofstream(arquivo, std::ios::binary) << conteudo;
        return arquivo;
    }
    const fs::path& caminho() const { return caminho_; }

private:
    fs::path caminho_;
};

// Caso comum: um planta.json real vira uma Aquisicao com os mesmos dados.
void testaArquivoValidoViraAquisicao() {
    DiretorioTemporario dir;
    const Aquisicao a = LeitorAquisicao::ler(dir.escrever("planta.json", documentoValido().dump()));
    verificar(a.sessao() == "124d7959" && a.ciclo() == 3, "sessao e ciclo devem vir do arquivo");
    verificar(a.medicao("nivel").valor() == 47.004, "nivel deve vir do arquivo");
    verificar(a.medicao("temperatura").unidade() == "C", "unidade da temperatura deve vir do arquivo");
    verificar(a.atuadores().aquecedor() == 0.0, "atuadores observados devem vir do arquivo");
    verificar(a.erroComando() == std::optional<std::string>("arquivo de comando ausente"),
              "erro_comando deve vir do arquivo");
}

// Fronteira: null é permitido em erro_comando e motivo_seguro; inteiros podem vir em atuadores.
void testaNulosEInteirosPermitidos() {
    json doc = documentoValido();
    doc["erro_comando"] = nullptr;
    doc["motivo_seguro"] = nullptr;
    doc["atuadores"] = {{"bomba", 75}, {"aquecedor", 20}};
    const Aquisicao a = LeitorAquisicao::converter(doc);
    verificar(!a.erroComando() && !a.motivoSeguro(), "null deve virar ausencia de valor");
    verificar(a.atuadores().bomba() == 75.0, "inteiro 75 deve ser aceito como numero");
}

// Falha: os mesmos documentos usados pelo teste de contrato do professor, e arquivo ausente.
void testaDocumentosInvalidosSaoRecusados() {
    DiretorioTemporario dir;
    for (const std::string conteudo : {"{", "null", "[]", "{}", ""}) {
        verificarRecusa([&] { LeitorAquisicao::ler(dir.escrever("planta.json", conteudo)); },
                        "documento '" + conteudo + "'");
    }
    verificarRecusa([&] { LeitorAquisicao::ler(dir.caminho() / "nao_existe.json"); }, "arquivo ausente");
}

// Falha: tipos diferentes do contrato não são convertidos.
void testaTiposErradosSaoRecusados() {
    const std::function<void(json&)> alteracoes[] = {
        [](json& d) { d["ciclo"] = "3"; },
        [](json& d) { d["ciclo"] = 3.0; },
        [](json& d) { d["ciclo"] = true; },
        [](json& d) { d["versao"] = true; },
        [](json& d) { d["sessao"] = 123; },
        [](json& d) { d["leituras"][0]["valor"] = "48.5"; },
        [](json& d) { d["leituras"][0]["valor"] = true; },
        [](json& d) { d["leituras"][0]["valor"] = nullptr; },
        [](json& d) { d["atuadores"]["bomba"] = "0"; },
        [](json& d) { d["erro_comando"] = 5; },
        [](json& d) { d["leituras"] = json::object(); },
    };
    int caso = 0;
    for (const auto& alterar : alteracoes) {
        json doc = documentoValido();
        alterar(doc);
        verificarRecusa([&] { LeitorAquisicao::converter(doc); },
                        "tipo errado #" + std::to_string(caso++) + ": " + doc.dump());
    }
}

// Falha: campos faltando ou além do contrato (decisão da equipe: recusar campos extras).
void testaCamposFaltandoOuExtrasSaoRecusados() {
    const std::function<void(json&)> alteracoes[] = {
        [](json& d) { d.erase("ciclo"); },
        [](json& d) { d.erase("motivo_seguro"); },
        [](json& d) { d["umidade"] = 30; },
        [](json& d) { d["leituras"][0].erase("unidade"); },
        [](json& d) { d["leituras"][0]["calibrado"] = true; },
        [](json& d) { d["atuadores"]["valvula"] = 10.0; },
        [](json& d) { d["atuadores"].erase("aquecedor"); },
    };
    int caso = 0;
    for (const auto& alterar : alteracoes) {
        json doc = documentoValido();
        alterar(doc);
        verificarRecusa([&] { LeitorAquisicao::converter(doc); },
                        "campo #" + std::to_string(caso++) + ": " + doc.dump());
    }
}

// Falha: regras de valor das outras classes chegam como ErroAquisicao.
void testaRegrasDeValorViramErroAquisicao() {
    json nivelAlto = documentoValido();
    nivelAlto["leituras"][0]["valor"] = 150.0;
    verificarRecusa([&] { LeitorAquisicao::converter(nivelAlto); }, "nivel 150");

    json semTemperatura = documentoValido();
    semTemperatura["leituras"].erase(1);
    verificarRecusa([&] { LeitorAquisicao::converter(semTemperatura); }, "sem temperatura");

    json versao2 = documentoValido();
    versao2["versao"] = 2;
    verificarRecusa([&] { LeitorAquisicao::converter(versao2); }, "versao 2");

    json bombaNegativa = documentoValido();
    bombaNegativa["atuadores"]["bomba"] = -1.0;
    verificarRecusa([&] { LeitorAquisicao::converter(bombaNegativa); }, "bomba -1");
}

}  // namespace

int main() {
    try {
        testaArquivoValidoViraAquisicao();
        testaNulosEInteirosPermitidos();
        testaDocumentosInvalidosSaoRecusados();
        testaTiposErradosSaoRecusados();
        testaCamposFaltandoOuExtrasSaoRecusados();
        testaRegrasDeValorViramErroAquisicao();
        std::cout << "OK: LeitorAquisicao - arquivo valido, nulos permitidos, documentos invalidos, "
                     "tipos errados, campos faltando/extras e regras de valor\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: LeitorAquisicao - " << erro.what() << '\n';
        return 1;
    }
}
