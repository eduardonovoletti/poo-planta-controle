// Testes autorais de Alarme, RegraLimite e AvaliadorAlarmes (etapa 02).

#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "avaliador_alarmes.hpp"
#include "leitor_aquisicao.hpp"

using nlohmann::json;

namespace {

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

void verificarRecusa(const std::function<void()>& acao, const std::string& caso) {
    try {
        acao();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("deveria lancar invalid_argument: " + caso);
}

Aquisicao aquisicao(double nivel, double temperatura) {
    return LeitorAquisicao::converter({
        {"versao", 1},
        {"sessao", "s1"},
        {"ciclo", 1},
        {"timestamp", "2026-12-06T20:00:00Z"},
        {"leituras",
         {{{"tag", "LT-01"}, {"tipo", "nivel"}, {"valor", nivel}, {"unidade", "%"}, {"status", "operando"}},
          {{"tag", "TT-01"}, {"tipo", "temperatura"}, {"valor", temperatura}, {"unidade", "C"}, {"status", "operando"}}}},
        {"atuadores", {{"bomba", 0.0}, {"aquecedor", 0.0}}},
        {"ultimo_comando", 0},
        {"erro_comando", nullptr},
        {"motivo_seguro", nullptr},
    });
}

std::vector<std::string> codigos(const std::vector<Alarme>& alarmes) {
    std::vector<std::string> resultado;
    for (const Alarme& alarme : alarmes) {
        resultado.push_back(alarme.codigo());
    }
    return resultado;
}

// Caso comum: dentro da faixa não há alarme; fora dela, os alarmes saem na ordem das regras.
void testaAlarmesDoCenario() {
    const AvaliadorAlarmes avaliador = AvaliadorAlarmes::doCenario();
    verificar(avaliador.avaliar(aquisicao(60.0, 40.0)).empty(), "operacao normal nao deve gerar alarme");

    const std::vector<Alarme> ativos = avaliador.avaliar(aquisicao(15.0, 52.0));
    verificar(codigos(ativos) == std::vector<std::string>{"NIVEL_BAIXO", "TEMP_ALTA"},
              "nivel 15 e temperatura 52 devem gerar NIVEL_BAIXO e TEMP_ALTA, nessa ordem");
    verificar(ativos.at(0).severidade() == "critico", "NIVEL_BAIXO e critico");
    verificar(ativos.at(1).severidade() == "aviso", "TEMP_ALTA e aviso");
    verificar(!ativos.at(0).mensagem().empty(), "alarme precisa de mensagem");

    verificar(codigos(avaliador.avaliar(aquisicao(95.0, 25.0))) == std::vector<std::string>{"NIVEL_ALTO"},
              "nivel 95 deve gerar so NIVEL_ALTO");
}

// Fronteira: os limites são inclusivos. Valor no limite ativa; logo antes, não.
void testaLimitesInclusivos() {
    const AvaliadorAlarmes avaliador = AvaliadorAlarmes::doCenario();
    auto ativo = [&](double nivel, double temperatura, const std::string& codigo) {
        for (const Alarme& alarme : avaliador.avaliar(aquisicao(nivel, temperatura))) {
            if (alarme.codigo() == codigo) {
                return true;
            }
        }
        return false;
    };
    verificar(ativo(19.9, 40.0, "NIVEL_BAIXO"), "19,9 % deve ativar NIVEL_BAIXO");
    verificar(ativo(20.0, 40.0, "NIVEL_BAIXO"), "20,0 % (no limite) deve ativar NIVEL_BAIXO");
    verificar(!ativo(20.1, 40.0, "NIVEL_BAIXO"), "20,1 % nao deve ativar NIVEL_BAIXO");

    verificar(!ativo(89.9, 40.0, "NIVEL_ALTO"), "89,9 % nao deve ativar NIVEL_ALTO");
    verificar(ativo(90.0, 40.0, "NIVEL_ALTO"), "90,0 % (no limite) deve ativar NIVEL_ALTO");
    verificar(ativo(90.1, 40.0, "NIVEL_ALTO"), "90,1 % deve ativar NIVEL_ALTO");

    verificar(!ativo(60.0, 49.9, "TEMP_ALTA"), "49,9 C nao deve ativar TEMP_ALTA");
    verificar(ativo(60.0, 50.0, "TEMP_ALTA"), "50,0 C (no limite) deve ativar TEMP_ALTA");
    verificar(ativo(60.0, 50.1, "TEMP_ALTA"), "50,1 C deve ativar TEMP_ALTA");
}

// Caso comum: uma regra criada com outros parâmetros funciona sem código novo.
void testaRegraParametrizada() {
    const RegraLimite regra("TEMP_BAIXA_TESTE", "temperatura", Direcao::MenorOuIgual, 30.0, "aviso", "Fria");
    verificar(regra.violada(30.0) && regra.violada(10.0) && !regra.violada(30.1),
              "regra <= 30 deve valer para 30 e 10 e nao para 30,1");
    const std::optional<Alarme> alarme = regra.avaliar(aquisicao(60.0, 25.0));
    verificar(alarme.has_value() && alarme->codigo() == "TEMP_BAIXA_TESTE" && alarme->mensagem() == "Fria",
              "a regra deve gerar o alarme com seus dados");
    verificar(!regra.avaliar(aquisicao(60.0, 35.0)).has_value(), "35 C nao viola a regra <= 30");
}

// Falha: dados de regra ou de alarme inválidos são recusados na criação.
void testaDadosInvalidosSaoRecusados() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    verificarRecusa([] { RegraLimite("X", "pressao", Direcao::MaiorOuIgual, 1.0, "aviso", "m"); }, "grandeza desconhecida");
    verificarRecusa([&] { RegraLimite("X", "nivel", Direcao::MaiorOuIgual, nan, "aviso", "m"); }, "limite NaN");
    verificarRecusa([] { RegraLimite("X", "nivel", Direcao::MaiorOuIgual, 1.0, "grave", "m"); }, "severidade desconhecida");
    verificarRecusa([] { RegraLimite("", "nivel", Direcao::MaiorOuIgual, 1.0, "aviso", "m"); }, "codigo vazio");
    verificarRecusa([] { RegraLimite("X", "nivel", Direcao::MaiorOuIgual, 1.0, "aviso", ""); }, "mensagem vazia");
    verificarRecusa([] { Alarme("X", "m", "Critico"); }, "severidade com maiuscula");
    verificarRecusa(
        [] {
            AvaliadorAlarmes({RegraLimite("X", "nivel", Direcao::MaiorOuIgual, 90.0, "aviso", "a"),
                              RegraLimite("X", "nivel", Direcao::MenorOuIgual, 10.0, "aviso", "b")});
        },
        "codigo repetido");
}

}  // namespace

int main() {
    try {
        testaAlarmesDoCenario();
        testaLimitesInclusivos();
        testaRegraParametrizada();
        testaDadosInvalidosSaoRecusados();
        std::cout << "OK: Alarmes - regras do cenario, limites inclusivos, regra parametrizada e dados invalidos\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: Alarmes - " << erro.what() << '\n';
        return 1;
    }
}
