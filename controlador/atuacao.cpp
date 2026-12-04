#include "atuacao.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace {

void validarPercentual(double valor, const std::string& nome) {
    if (!std::isfinite(valor) || valor < Atuacao::MINIMO || valor > Atuacao::MAXIMO) {
        throw std::invalid_argument("atuacao de " + nome + " fora da faixa [0, 100] ou nao finita");
    }
}

}  // namespace

Atuacao::Atuacao(double bomba, double aquecedor) : bomba_(bomba), aquecedor_(aquecedor) {
    validarPercentual(bomba_, "bomba");
    validarPercentual(aquecedor_, "aquecedor");
}
