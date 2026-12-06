// Testes autorais da classe Medicao (controlador/medicao.hpp).
// Retorna 0 se todos os casos passarem e 1 na primeira falha.

#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

#include "medicao.hpp"

namespace {

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

// Confere que criar a medição lança std::invalid_argument.
void verificarRecusa(const std::function<void()>& criar, const std::string& caso) {
    try {
        criar();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("deveria recusar: " + caso);
}

// Caso comum: uma leitura válida preserva exatamente os dados recebidos.
void testaLeituraValidaPreservaDados() {
    Medicao nivel("LT-01", "nivel", 48.5, "%", "operando");
    verificar(nivel.tag() == "LT-01", "tag deve ser preservada");
    verificar(nivel.tipo() == "nivel", "tipo deve ser preservado");
    verificar(nivel.valor() == 48.5, "valor deve ser preservado");
    verificar(nivel.unidade() == "%", "unidade deve ser preservada");
    verificar(nivel.status() == "operando", "status deve ser preservado");

    Medicao temperatura("TT-01", "temperatura", 24.25, "C", "operando");
    verificar(temperatura.valor() == 24.25, "temperatura valida deve ser preservada");
}

// Fronteira: a faixa válida do contrato é [0, 100], com os extremos incluídos.
void testaExtremosDaFaixaSaoAceitos() {
    verificar(Medicao("LT-01", "nivel", 0.0, "%", "operando").valor() == 0.0,
              "limite inferior 0 deve ser aceito");
    verificar(Medicao("LT-01", "nivel", 100.0, "%", "operando").valor() == 100.0,
              "limite superior 100 deve ser aceito");
}

// Falha: valores fora da faixa ou não finitos não viram medição.
void testaValorInvalidoERecusado() {
    verificarRecusa([] { Medicao("LT-01", "nivel", -0.1, "%", "operando"); }, "valor -0.1");
    verificarRecusa([] { Medicao("LT-01", "nivel", 100.1, "%", "operando"); }, "valor 100.1");
    verificarRecusa([] { Medicao("LT-01", "nivel", std::nan(""), "%", "operando"); }, "valor NaN");
    verificarRecusa([] {
        Medicao("LT-01", "nivel", std::numeric_limits<double>::infinity(), "%", "operando");
    }, "valor infinito");
}

// Falha: tipo, unidade, status e tag precisam ser coerentes com o contrato.
void testaDadosIncoerentesSaoRecusados() {
    verificarRecusa([] { Medicao("LT-01", "nivel", 50.0, "C", "operando"); }, "nivel em C");
    verificarRecusa([] { Medicao("TT-01", "temperatura", 30.0, "%", "operando"); }, "temperatura em %");
    verificarRecusa([] { Medicao("PT-01", "pressao", 50.0, "bar", "operando"); }, "tipo desconhecido");
    verificarRecusa([] { Medicao("LT-01", "nivel", 50.0, "%", "falha"); }, "status falha");
    verificarRecusa([] { Medicao("", "nivel", 50.0, "%", "operando"); }, "tag vazia");
}

}  // namespace

int main() {
    try {
        testaLeituraValidaPreservaDados();
        testaExtremosDaFaixaSaoAceitos();
        testaValorInvalidoERecusado();
        testaDadosIncoerentesSaoRecusados();
        std::cout << "OK: Medicao - leitura valida, extremos 0 e 100, recusa de valor e de dados incoerentes\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: Medicao - " << erro.what() << '\n';
        return 1;
    }
}
