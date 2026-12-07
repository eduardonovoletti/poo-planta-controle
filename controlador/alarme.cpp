#include "alarme.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "medicao.hpp"

Alarme::Alarme(std::string codigo, std::string mensagem, std::string severidade)
    : codigo_(std::move(codigo)), mensagem_(std::move(mensagem)), severidade_(std::move(severidade)) {
    if (codigo_.empty()) {
        throw std::invalid_argument("alarme sem codigo");
    }
    if (mensagem_.empty()) {
        throw std::invalid_argument("alarme sem mensagem");
    }
    if (severidade_ != "aviso" && severidade_ != "critico") {
        throw std::invalid_argument("severidade deve ser 'aviso' ou 'critico': '" + severidade_ + "'");
    }
}

RegraLimite::RegraLimite(std::string codigo, std::string grandeza, Direcao direcao, double limite,
                         std::string severidade, std::string mensagem)
    : codigo_(std::move(codigo)),
      grandeza_(std::move(grandeza)),
      direcao_(direcao),
      limite_(limite),
      severidade_(std::move(severidade)),
      mensagem_(std::move(mensagem)) {
    Medicao::unidadeEsperada(grandeza_);  // lança para grandeza desconhecida
    if (!std::isfinite(limite_)) {
        throw std::invalid_argument("limite da regra " + codigo_ + " nao e finito");
    }
    static_cast<void>(Alarme(codigo_, mensagem_, severidade_));  // valida código, mensagem e severidade já aqui
}

bool RegraLimite::violada(double valor) const {
    return direcao_ == Direcao::MenorOuIgual ? valor <= limite_ : valor >= limite_;
}

std::optional<Alarme> RegraLimite::avaliar(const Aquisicao& aquisicao) const {
    if (!violada(aquisicao.medicao(grandeza_).valor())) {
        return std::nullopt;
    }
    return Alarme(codigo_, mensagem_, severidade_);
}
