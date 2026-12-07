#include "politica_proporcional.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace {

void validarParametros(const ParametrosProporcional& p, const std::string& nome) {
    const bool finitos = std::isfinite(p.alvo) && std::isfinite(p.base) && std::isfinite(p.kp);
    if (!finitos || p.alvo < 0.0 || p.alvo > 100.0 || p.base < Atuacao::MINIMO || p.base > Atuacao::MAXIMO ||
        p.kp < 0.0) {
        throw std::invalid_argument("parametros proporcionais de " + nome + " invalidos");
    }
}

}  // namespace

PoliticaProporcional::PoliticaProporcional()
    : PoliticaProporcional({60.0, 100.0 / 3.0, 10.0}, {40.0, 160.0 / 3.0, 10.0}) {}

PoliticaProporcional::PoliticaProporcional(ParametrosProporcional nivel, ParametrosProporcional temperatura)
    : nivel_(nivel), temperatura_(temperatura) {
    validarParametros(nivel_, "nivel");
    validarParametros(temperatura_, "temperatura");
}

double PoliticaProporcional::calcular(double medicao, const ParametrosProporcional& parametros) {
    const double bruto = parametros.base + parametros.kp * (parametros.alvo - medicao);
    return std::clamp(bruto, Atuacao::MINIMO, Atuacao::MAXIMO);
}

Atuacao PoliticaProporcional::decidir(const Aquisicao& aquisicao) {
    return Atuacao(calcular(aquisicao.medicao("nivel").valor(), nivel_),
                   calcular(aquisicao.medicao("temperatura").valor(), temperatura_));
}
