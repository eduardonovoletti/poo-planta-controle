// Testes autorais da classe Aquisicao (controlador/aquisicao.hpp).

#include <chrono>
#include <functional>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "aquisicao.hpp"

namespace {

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

void verificarRecusa(const std::function<void()>& criar, const std::string& caso) {
    try {
        criar();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("deveria recusar: " + caso);
}

Medicao nivel(double valor = 47.004) { return Medicao("LT-01", "nivel", valor, "%", "operando"); }
Medicao temperatura(double valor = 24.25) {
    return Medicao("TT-01", "temperatura", valor, "C", "operando");
}

// Monta uma aquisição igual à gerada por "planta.simulador --passos 3 --seed 7",
// permitindo trocar um campo por vez nos casos de fronteira e falha.
struct Dados {
    int versao = 1;
    std::string sessao = "abc";
    long long ciclo = 3;
    std::string timestamp = "2026-12-03T21:18:19Z";
    std::vector<Medicao> medicoes{nivel(), temperatura()};
    long long ultimoComando = 0;
    std::optional<std::string> motivo = std::string("sem_arquivo");

    Aquisicao criar() const {
        return Aquisicao(versao, sessao, ciclo, timestamp, medicoes, Atuacao(0.0, 0.0),
                         ultimoComando, std::string("arquivo de comando ausente"), motivo);
    }
};

// Caso comum: os dados válidos são preservados e as medições podem ser consultadas por tipo.
void testaAquisicaoValidaPreservaDados() {
    const Aquisicao a = Dados{}.criar();
    verificar(a.versao() == 1, "versao deve ser preservada");
    verificar(a.sessao() == "abc" && a.ciclo() == 3, "sessao e ciclo devem ser preservados");
    verificar(a.timestamp() == "2026-12-03T21:18:19Z", "timestamp deve ser preservado");
    verificar(a.medicao("nivel").valor() == 47.004, "nivel deve ser encontrado pelo tipo");
    verificar(a.medicao("temperatura").valor() == 24.25, "temperatura deve ser encontrada pelo tipo");
    verificar(a.atuadores().bomba() == 0.0, "atuadores observados devem ser preservados");
    verificar(a.erroComando() == std::optional<std::string>("arquivo de comando ausente"),
              "erro_comando deve ser preservado");
    verificar(a.motivoSeguro() == std::optional<std::string>("sem_arquivo"),
              "motivo_seguro deve ser preservado");
}

// Identidade: só é a mesma aquisição se sessão E ciclo forem iguais.
void testaIdentidadePorSessaoECiclo() {
    const Aquisicao a = Dados{}.criar();
    verificar(a.mesmaIdentidade("abc", 3), "mesma sessao e ciclo devem ser a mesma aquisicao");
    verificar(!a.mesmaIdentidade("xyz", 3), "outra sessao com o mesmo ciclo e outra aquisicao (reinicio)");
    verificar(!a.mesmaIdentidade("abc", 4), "mesma sessao com outro ciclo e outra aquisicao");

    // O timestamp não participa da identidade: dois ciclos podem cair no mesmo segundo.
    Dados mesmoSegundo;
    mesmoSegundo.ciclo = 4;
    verificar(!mesmoSegundo.criar().mesmaIdentidade("abc", 3),
              "mesmo timestamp com ciclo diferente nao pode ser a mesma aquisicao");
}

// Fronteira: menores valores aceitos e primeiros valores recusados.
void testaFronteirasDeCicloEComando() {
    Dados primeiroCiclo;
    primeiroCiclo.ciclo = 1;
    verificar(primeiroCiclo.criar().ciclo() == 1, "ciclo 1 deve ser aceito");

    Dados cicloZero;
    cicloZero.ciclo = 0;
    verificarRecusa([&] { cicloZero.criar(); }, "ciclo 0");

    Dados comandoNegativo;
    comandoNegativo.ultimoComando = -1;
    verificarRecusa([&] { comandoNegativo.criar(); }, "ultimo_comando -1");

    Dados semMotivo;
    semMotivo.motivo = std::nullopt;
    verificar(!semMotivo.criar().motivoSeguro().has_value(), "motivo_seguro null deve ser aceito");
}

// Falha: o conjunto de medições precisa ter exatamente um nível e uma temperatura.
void testaConjuntoDeMedicoesIncompletoERecusado() {
    Dados semTemperatura;
    semTemperatura.medicoes = {nivel()};
    verificarRecusa([&] { semTemperatura.criar(); }, "sem temperatura");

    Dados nivelDuplicado;
    nivelDuplicado.medicoes = {nivel(), nivel(50.0), temperatura()};
    verificarRecusa([&] { nivelDuplicado.criar(); }, "nivel duplicado");

    Dados vazio;
    vazio.medicoes = {};
    verificarRecusa([&] { vazio.criar(); }, "sem leituras");
}

// Falha: campos do envelope fora do contrato.
void testaEnvelopeInvalidoERecusado() {
    Dados versao2;
    versao2.versao = 2;
    verificarRecusa([&] { versao2.criar(); }, "versao 2");

    Dados semSessao;
    semSessao.sessao = "";
    verificarRecusa([&] { semSessao.criar(); }, "sessao vazia");

    Dados motivoEstranho;
    motivoEstranho.motivo = std::string("qualquer");
    verificarRecusa([&] { motivoEstranho.criar(); }, "motivo_seguro desconhecido");
}

// Timestamp: formato exato do contrato, data existente e conversão correta para instante.
void testaTimestamp() {
    using std::chrono::seconds;
    using std::chrono::system_clock;
    verificar(Aquisicao::converterTimestamp("1970-01-01T00:00:10Z") ==
                  system_clock::time_point(seconds(10)),
              "timestamp deve ser convertido em UTC");
    verificar(Aquisicao::converterTimestamp("2024-02-29T23:59:59Z") >
                  Aquisicao::converterTimestamp("2024-02-29T23:59:58Z"),
              "29/02 de ano bissexto deve ser aceito e manter a ordem");

    verificarRecusa([] { Aquisicao::converterTimestamp("2026-12-03 21:18:19"); }, "sem T e Z");
    verificarRecusa([] { Aquisicao::converterTimestamp("2026-12-03T21:18:19"); }, "sem Z");
    verificarRecusa([] { Aquisicao::converterTimestamp("2026-02-30T10:00:00Z"); }, "30 de fevereiro");
    verificarRecusa([] { Aquisicao::converterTimestamp("2026-12-03T24:00:00Z"); }, "hora 24");
    verificarRecusa([] { Aquisicao::converterTimestamp(""); }, "timestamp vazio");
}

}  // namespace

int main() {
    try {
        testaAquisicaoValidaPreservaDados();
        testaIdentidadePorSessaoECiclo();
        testaFronteirasDeCicloEComando();
        testaConjuntoDeMedicoesIncompletoERecusado();
        testaEnvelopeInvalidoERecusado();
        testaTimestamp();
        std::cout << "OK: Aquisicao - dados preservados, identidade por sessao/ciclo, fronteiras, "
                     "medicoes incompletas, envelope e timestamp\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: Aquisicao - " << erro.what() << '\n';
        return 1;
    }
}
