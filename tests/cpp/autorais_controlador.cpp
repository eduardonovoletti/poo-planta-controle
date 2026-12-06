// Testes autorais do Controlador (etapa 01: aquisição -> telemetria).
// Usam uma pasta temporária como diretório de dados.

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

#include "arquivo_json.hpp"
#include "controlador.hpp"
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
    throw std::runtime_error("deveria lancar ErroAquisicao: " + caso);
}

json aquisicao(const std::string& sessao, long long ciclo, double nivel) {
    return {{"versao", 1},
            {"sessao", sessao},
            {"ciclo", ciclo},
            {"timestamp", "2026-12-06T20:00:00Z"},
            {"leituras",
             {{{"tag", "LT-01"}, {"tipo", "nivel"}, {"valor", nivel}, {"unidade", "%"}, {"status", "operando"}},
              {{"tag", "TT-01"}, {"tipo", "temperatura"}, {"valor", 25.0}, {"unidade", "C"}, {"status", "operando"}}}},
            {"atuadores", {{"bomba", 0.0}, {"aquecedor", 0.0}}},
            {"ultimo_comando", 0},
            {"erro_comando", nullptr},
            {"motivo_seguro", "sem_arquivo"}};
}

class DiretorioDados {
public:
    DiretorioDados() {
        const auto marca = std::chrono::steady_clock::now().time_since_epoch().count();
        caminho_ = fs::temp_directory_path() / ("autorais_controlador_" + std::to_string(marca));
        fs::create_directories(caminho_);
    }
    ~DiretorioDados() {
        std::error_code ignorado;
        fs::remove_all(caminho_, ignorado);
    }
    const fs::path& caminho() const { return caminho_; }
    void publicarPlanta(const json& documento) const {
        ArquivoJson::gravarAtomico(caminho_ / "planta.json", documento);
    }
    void escreverPlantaBruta(const std::string& texto) const {
        std::ofstream(caminho_ / "planta.json", std::ios::binary) << texto;
    }

private:
    fs::path caminho_;
};

// Caso comum: aquisição válida gera telemetria com a mesma origem e alarmes vazios.
void testaAquisicaoValidaPublicaTelemetria() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0));
    Controlador controlador(dir.caminho());
    verificar(controlador.processarCiclo() == ResultadoCiclo::Processado, "primeiro ciclo deve ser processado");
    const json telemetria = ArquivoJson::ler(controlador.caminhoTelemetria());
    verificar(telemetria.at("sessao") == "s1" && telemetria.at("ciclo") == 1, "telemetria deve preservar a origem");
    verificar(telemetria.at("leituras").at(0).at("valor") == 50.0, "telemetria deve trazer a leitura");
    verificar(telemetria.at("alarmes") == json::array(), "telemetria deve ter alarmes vazios");
    verificar(controlador.ultimaSessao() == std::optional<std::string>("s1") &&
                  controlador.ultimoCiclo() == std::optional<long long>(1),
              "controlador deve registrar a identidade publicada");
}

// Releitura: o mesmo ciclo não é republicado; um ciclo novo e uma sessão nova são.
void testaRepeticaoECicloNovo() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0));
    Controlador controlador(dir.caminho());
    controlador.processarCiclo();

    fs::remove(controlador.caminhoTelemetria());
    verificar(controlador.processarCiclo() == ResultadoCiclo::Repetido, "mesmo ciclo deve ser Repetido");
    verificar(!fs::exists(controlador.caminhoTelemetria()), "ciclo repetido nao pode regravar a telemetria");

    dir.publicarPlanta(aquisicao("s1", 2, 52.0));
    verificar(controlador.processarCiclo() == ResultadoCiclo::Processado, "ciclo novo deve ser processado");
    verificar(ArquivoJson::ler(controlador.caminhoTelemetria()).at("ciclo") == 2, "telemetria deve ir ao ciclo 2");

    dir.publicarPlanta(aquisicao("s2", 2, 40.0));  // planta reiniciada com o mesmo número de ciclo
    verificar(controlador.processarCiclo() == ResultadoCiclo::Processado,
              "sessao nova com o mesmo ciclo deve ser processada");
    verificar(ArquivoJson::ler(controlador.caminhoTelemetria()).at("sessao") == "s2",
              "telemetria deve ir para a sessao nova");
}

// Falha: entrada inválida ou ausente lança erro e preserva a telemetria anterior.
void testaEntradaInvalidaPreservaTelemetria() {
    DiretorioDados dir;
    Controlador controlador(dir.caminho());
    verificarRecusa([&] { controlador.processarCiclo(); }, "planta.json ausente");

    const json anterior = {{"anterior", true}};
    ArquivoJson::gravarAtomico(controlador.caminhoTelemetria(), anterior);
    for (const std::string texto : {"{", "null", "[]", "{}"}) {
        dir.escreverPlantaBruta(texto);
        verificarRecusa([&] { controlador.processarCiclo(); }, "documento '" + texto + "'");
        verificar(ArquivoJson::ler(controlador.caminhoTelemetria()) == anterior,
                  "entrada invalida nao pode sobrescrever a telemetria: '" + texto + "'");
    }
    verificar(!controlador.ultimoCiclo().has_value(), "falha nao pode registrar identidade");
}

// Recuperação: depois de uma entrada inválida, a próxima aquisição válida é publicada.
void testaRecuperacaoAposArquivoInvalido() {
    DiretorioDados dir;
    Controlador controlador(dir.caminho());
    dir.escreverPlantaBruta("{\"versao\": 1, ");  // como um arquivo truncado
    verificarRecusa([&] { controlador.processarCiclo(); }, "arquivo truncado");
    dir.publicarPlanta(aquisicao("s1", 7, 61.0));
    verificar(controlador.processarCiclo() == ResultadoCiclo::Processado, "deve recuperar apos arquivo invalido");
    verificar(ArquivoJson::ler(controlador.caminhoTelemetria()).at("ciclo") == 7, "telemetria deve ser a recuperada");
}

}  // namespace

int main() {
    try {
        testaAquisicaoValidaPublicaTelemetria();
        testaRepeticaoECicloNovo();
        testaEntradaInvalidaPreservaTelemetria();
        testaRecuperacaoAposArquivoInvalido();
        std::cout << "OK: Controlador - publica telemetria, nao republica ciclo repetido, sessao nova, "
                     "entrada invalida preserva telemetria e recuperacao\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: Controlador - " << erro.what() << '\n';
        return 1;
    }
}
