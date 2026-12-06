// Testes autorais da classe Atuacao (controlador/atuacao.hpp).

#include <cmath>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

#include "atuacao.hpp"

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

// Caso comum: os percentuais recebidos são preservados.
void testaValoresSaoPreservados() {
    Atuacao a(75.0, 20.0);
    verificar(a.bomba() == 75.0, "bomba deve ser preservada");
    verificar(a.aquecedor() == 20.0, "aquecedor deve ser preservado");
}

// Fronteira: 0 e 100 fazem parte da faixa do contrato.
void testaExtremosSaoAceitos() {
    Atuacao desligada(0.0, 0.0);
    verificar(desligada.bomba() == 0.0 && desligada.aquecedor() == 0.0, "0 deve ser aceito");
    Atuacao maxima(100.0, 100.0);
    verificar(maxima.bomba() == 100.0 && maxima.aquecedor() == 100.0, "100 deve ser aceito");
}

// Falha: fora da faixa ou não finito, em qualquer um dos dois atuadores.
void testaValoresInvalidosSaoRecusados() {
    verificarRecusa([] { Atuacao(-0.1, 0.0); }, "bomba -0.1");
    verificarRecusa([] { Atuacao(100.1, 0.0); }, "bomba 100.1");
    verificarRecusa([] { Atuacao(0.0, -0.1); }, "aquecedor -0.1");
    verificarRecusa([] { Atuacao(0.0, 100.1); }, "aquecedor 100.1");
    verificarRecusa([] { Atuacao(std::nan(""), 0.0); }, "bomba NaN");
    verificarRecusa([] { Atuacao(0.0, std::nan("")); }, "aquecedor NaN");
}

}  // namespace

int main() {
    try {
        testaValoresSaoPreservados();
        testaExtremosSaoAceitos();
        testaValoresInvalidosSaoRecusados();
        std::cout << "OK: Atuacao - valores preservados, extremos 0 e 100, recusa fora da faixa e NaN\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: Atuacao - " << erro.what() << '\n';
        return 1;
    }
}
