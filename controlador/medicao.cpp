#include "medicao.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

std::string Medicao::unidadeEsperada(const std::string& tipo) {
    if (tipo == "nivel") {
        return "%";
    }
    if (tipo == "temperatura") {
        return "C";
    }
    throw std::invalid_argument("tipo de grandeza desconhecido: '" + tipo + "'");
}

Medicao::Medicao(std::string tag, std::string tipo, double valor,
                 std::string unidade, std::string status)
    : tag_(std::move(tag)),
      tipo_(std::move(tipo)),
      valor_(valor),
      unidade_(std::move(unidade)),
      status_(std::move(status)) {
    if (tag_.empty()) {
        throw std::invalid_argument("medicao sem tag");
    }
    const std::string esperada = unidadeEsperada(tipo_);
    if (unidade_ != esperada) {
        throw std::invalid_argument("unidade '" + unidade_ + "' incompativel com " + tipo_ +
                                    " (esperado '" + esperada + "')");
    }
    if (status_ != "operando") {
        throw std::invalid_argument("medicao " + tag_ + " com status '" + status_ + "'");
    }
    if (!std::isfinite(valor_) || valor_ < VALOR_MINIMO || valor_ > VALOR_MAXIMO) {
        throw std::invalid_argument("valor de " + tag_ + " fora da faixa [0, 100] ou nao finito");
    }
}
