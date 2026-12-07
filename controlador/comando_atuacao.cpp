#include "comando_atuacao.hpp"

#include <stdexcept>
#include <utility>

ComandoAtuacao::ComandoAtuacao(std::string sessao, long long id, long long cicloEmissao, Atuacao atuacao,
                               SituacaoComando situacao)
    : sessao_(std::move(sessao)), id_(id), cicloEmissao_(cicloEmissao), atuacao_(atuacao), situacao_(situacao) {
    if (sessao_.empty()) {
        throw std::invalid_argument("comando sem sessao");
    }
    if (id_ < 1) {
        throw std::invalid_argument("id do comando deve ser >= 1");
    }
    if (cicloEmissao_ < 1) {
        throw std::invalid_argument("ciclo de emissao do comando deve ser >= 1");
    }
}

SituacaoComando ComandoAtuacao::acompanhar(long long ultimoComandoDaPlanta, long long cicloAtual,
                                           bool plantaInformouExpiracao) {
    if (situacao_ == SituacaoComando::Expirado) {
        return situacao_;
    }
    if (ultimoComandoDaPlanta >= id_) {
        situacao_ = SituacaoComando::Confirmado;
    }
    if (situacao_ == SituacaoComando::Confirmado) {
        // Só este comando expirou se ele ainda é o último aceito pela planta.
        if (plantaInformouExpiracao && ultimoComandoDaPlanta == id_) {
            situacao_ = SituacaoComando::Expirado;
        }
    } else if (cicloAtual - cicloEmissao_ >= PRAZO_CICLOS) {
        situacao_ = SituacaoComando::Expirado;
    }
    return situacao_;
}

nlohmann::json ComandoAtuacao::paraContrato() const {
    return {{"versao", 1},
            {"sessao", sessao_},
            {"id", id_},
            {"atuadores", {{"bomba", atuacao_.bomba()}, {"aquecedor", atuacao_.aquecedor()}}}};
}

std::string ComandoAtuacao::textoSituacao(SituacaoComando situacao) {
    switch (situacao) {
        case SituacaoComando::Confirmado:
            return "confirmado";
        case SituacaoComando::Expirado:
            return "expirado";
        case SituacaoComando::Pendente:
            break;
    }
    return "pendente";
}

SituacaoComando ComandoAtuacao::situacaoDoTexto(const std::string& texto) {
    if (texto == "pendente") {
        return SituacaoComando::Pendente;
    }
    if (texto == "confirmado") {
        return SituacaoComando::Confirmado;
    }
    if (texto == "expirado") {
        return SituacaoComando::Expirado;
    }
    throw std::invalid_argument("situacao de comando desconhecida: '" + texto + "'");
}
