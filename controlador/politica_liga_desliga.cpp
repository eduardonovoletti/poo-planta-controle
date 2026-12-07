#include "politica_liga_desliga.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace {

void validarFaixa(const Faixa& faixa, const std::string& nome) {
    const bool finita = std::isfinite(faixa.minimo) && std::isfinite(faixa.maximo);
    if (!finita || faixa.minimo < 0.0 || faixa.maximo > 100.0 || faixa.minimo >= faixa.maximo) {
        throw std::invalid_argument("faixa de " + nome + " invalida: exige 0 <= minimo < maximo <= 100");
    }
}

}  // namespace

PoliticaLigaDesliga::PoliticaLigaDesliga() : PoliticaLigaDesliga({55.0, 65.0}, {38.0, 42.0}) {}

PoliticaLigaDesliga::PoliticaLigaDesliga(Faixa nivel, Faixa temperatura)
    : nivel_(nivel), temperatura_(temperatura), ultimaDecisao_(0.0, 0.0) {
    validarFaixa(nivel_, "nivel");
    validarFaixa(temperatura_, "temperatura");
}

double PoliticaLigaDesliga::decidirAtuador(double medicao, Faixa faixa, double anterior) {
    if (medicao < faixa.minimo) {
        return Atuacao::MAXIMO;
    }
    if (medicao > faixa.maximo) {
        return Atuacao::MINIMO;
    }
    return anterior;
}

Atuacao PoliticaLigaDesliga::decidir(const Aquisicao& aquisicao) {
    ultimaDecisao_ = Atuacao(
        decidirAtuador(aquisicao.medicao("nivel").valor(), nivel_, ultimaDecisao_.bomba()),
        decidirAtuador(aquisicao.medicao("temperatura").valor(), temperatura_, ultimaDecisao_.aquecedor()));
    return ultimaDecisao_;
}

void PoliticaLigaDesliga::restaurar(const std::optional<Atuacao>& memoria) {
    ultimaDecisao_ = memoria.value_or(Atuacao(0.0, 0.0));
}
