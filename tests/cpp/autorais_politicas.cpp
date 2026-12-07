// Testes autorais das políticas de controle (Strategy, etapa 02):
// PoliticaLigaDesliga, PoliticaProporcional e a fábrica PoliticaControle::criar.

#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include "leitor_aquisicao.hpp"
#include "politica_liga_desliga.hpp"
#include "politica_proporcional.hpp"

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

bool perto(double a, double b) { return std::fabs(a - b) < 1e-9; }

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

// Caso comum: abaixo da faixa liga, acima desliga, dentro mantém a decisão anterior.
void testaLigaDesligaComHisterese() {
    PoliticaLigaDesliga politica;
    Atuacao a = politica.decidir(aquisicao(50.0, 25.0));
    verificar(a.bomba() == 100.0 && a.aquecedor() == 100.0, "abaixo das faixas deve ligar os dois atuadores");

    a = politica.decidir(aquisicao(58.0, 40.0));
    verificar(a.bomba() == 100.0 && a.aquecedor() == 100.0, "dentro das faixas deve manter ligado");

    a = politica.decidir(aquisicao(66.0, 43.0));
    verificar(a.bomba() == 0.0 && a.aquecedor() == 0.0, "acima das faixas deve desligar os dois");

    a = politica.decidir(aquisicao(58.0, 40.0));
    verificar(a.bomba() == 0.0 && a.aquecedor() == 0.0, "dentro das faixas deve manter desligado");
}

// Fronteira: as bordas da faixa (55 e 65) pertencem à faixa e mantêm a decisão.
void testaBordasDaFaixa() {
    const Faixa faixa{55.0, 65.0};
    verificar(PoliticaLigaDesliga::decidirAtuador(54.9, faixa, 0.0) == 100.0, "54,9 deve ligar");
    verificar(PoliticaLigaDesliga::decidirAtuador(55.0, faixa, 0.0) == 0.0, "55,0 deve manter desligado");
    verificar(PoliticaLigaDesliga::decidirAtuador(55.0, faixa, 100.0) == 100.0, "55,0 deve manter ligado");
    verificar(PoliticaLigaDesliga::decidirAtuador(65.0, faixa, 100.0) == 100.0, "65,0 deve manter ligado");
    verificar(PoliticaLigaDesliga::decidirAtuador(65.1, faixa, 100.0) == 0.0, "65,1 deve desligar");
}

// Caso comum: a memória salva é restaurada; sem memória, a política parte de tudo desligado.
void testaMemoriaDoLigaDesliga() {
    PoliticaLigaDesliga politica;
    politica.restaurar(Atuacao(100.0, 0.0));
    Atuacao a = politica.decidir(aquisicao(58.0, 40.0));
    verificar(a.bomba() == 100.0 && a.aquecedor() == 0.0, "deve manter a decisao restaurada dentro da faixa");
    verificar(politica.memoria().has_value() && politica.memoria()->bomba() == 100.0,
              "memoria deve ser a ultima decisao");

    politica.restaurar(std::nullopt);
    a = politica.decidir(aquisicao(58.0, 40.0));
    verificar(a.bomba() == 0.0 && a.aquecedor() == 0.0, "sem memoria, parte de tudo desligado");
}

// Caso comum: exemplos numéricos do CENARIO.md (seção 5).
void testaProporcionalExemplosDoCenario() {
    PoliticaProporcional politica;
    verificar(perto(politica.decidir(aquisicao(58.0, 40.0)).bomba(), 100.0 / 3.0 + 20.0),
              "nivel 58 deve pedir 53,3 % de bomba");
    verificar(perto(politica.decidir(aquisicao(62.0, 40.0)).bomba(), 100.0 / 3.0 - 20.0),
              "nivel 62 deve pedir 13,3 % de bomba");
    verificar(perto(politica.decidir(aquisicao(60.0, 40.0)).bomba(), 100.0 / 3.0),
              "no alvo deve pedir a base de equilibrio da bomba");
    verificar(perto(politica.decidir(aquisicao(60.0, 40.0)).aquecedor(), 160.0 / 3.0),
              "no alvo deve pedir a base de equilibrio do aquecedor");
}

// Fronteira: o resultado é limitado a [0, 100].
void testaProporcionalLimitado() {
    PoliticaProporcional politica;
    Atuacao a = politica.decidir(aquisicao(50.0, 25.0));
    verificar(a.bomba() == 100.0 && a.aquecedor() == 100.0, "erro grande positivo deve limitar em 100");
    a = politica.decidir(aquisicao(70.0, 50.0));
    verificar(a.bomba() == 0.0 && a.aquecedor() == 0.0, "erro grande negativo deve limitar em 0");
}

// Diferença exigida entre as estratégias: nível 58 % com a bomba ligada.
// Liga-desliga mantém 100 %; proporcional pede 53,3 %. A proporcional não guarda estado.
void testaEstrategiasDiferentesMesmaLeitura() {
    std::unique_ptr<PoliticaControle> ligaDesliga = PoliticaControle::criar("liga-desliga");
    std::unique_ptr<PoliticaControle> proporcional = PoliticaControle::criar("proporcional");
    ligaDesliga->restaurar(Atuacao(100.0, 0.0));  // bomba ligada
    proporcional->restaurar(Atuacao(100.0, 0.0));  // não deve ter efeito

    const Aquisicao leitura = aquisicao(58.0, 40.0);
    verificar(ligaDesliga->decidir(leitura).bomba() == 100.0, "liga-desliga deve manter 100 %");
    verificar(perto(proporcional->decidir(leitura).bomba(), 160.0 / 3.0), "proporcional deve pedir 53,3 %");
    verificar(perto(proporcional->decidir(leitura).bomba(), 160.0 / 3.0), "proporcional deve repetir a decisao");
    verificar(!proporcional->memoria().has_value(), "proporcional nao tem memoria");
    verificar(ligaDesliga->nome() == "liga-desliga" && proporcional->nome() == "proporcional",
              "fabrica deve criar a politica pedida");
}

// Falha: parâmetros e nomes inválidos são recusados.
void testaParametrosInvalidos() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    verificarRecusa([] { PoliticaLigaDesliga({65.0, 55.0}, {38.0, 42.0}); }, "minimo maior que maximo");
    verificarRecusa([] { PoliticaLigaDesliga({55.0, 55.0}, {38.0, 42.0}); }, "minimo igual ao maximo");
    verificarRecusa([] { PoliticaLigaDesliga({55.0, 65.0}, {38.0, 101.0}); }, "maximo acima de 100");
    verificarRecusa([&] { PoliticaLigaDesliga({nan, 65.0}, {38.0, 42.0}); }, "faixa NaN");
    verificarRecusa([] { PoliticaProporcional({60.0, 33.3, -1.0}, {40.0, 53.3, 10.0}); }, "kp negativo");
    verificarRecusa([] { PoliticaProporcional({60.0, 101.0, 10.0}, {40.0, 53.3, 10.0}); }, "base acima de 100");
    verificarRecusa([&] { PoliticaProporcional({60.0, 33.3, 10.0}, {nan, 53.3, 10.0}); }, "alvo NaN");
    verificarRecusa([] { PoliticaControle::criar("pid"); }, "politica desconhecida");
    verificarRecusa([] { PoliticaControle::criar(""); }, "nome vazio");
}

}  // namespace

int main() {
    try {
        testaLigaDesligaComHisterese();
        testaBordasDaFaixa();
        testaMemoriaDoLigaDesliga();
        testaProporcionalExemplosDoCenario();
        testaProporcionalLimitado();
        testaEstrategiasDiferentesMesmaLeitura();
        testaParametrosInvalidos();
        std::cout << "OK: Politicas - histerese, bordas, memoria, exemplos do cenario, limites, "
                     "estrategias diferentes e parametros invalidos\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: Politicas - " << erro.what() << '\n';
        return 1;
    }
}
