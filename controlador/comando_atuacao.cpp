#include "comando_atuacao.hpp"

#include <stdexcept>
#include <utility>

ComandoAtuacao::ComandoAtuacao(std::string sessao, long long id, Atuacao atuacao, SituacaoComando situacao)
    : sessao_(std::move(sessao)), id_(id), atuacao_(atuacao), situacao_(situacao) {
    if (sessao_.empty()) {
        throw std::invalid_argument("comando sem sessao");
    }
    if (id_ < 1) {
        throw std::invalid_argument("id do comando deve ser >= 1");
    }
}

bool ComandoAtuacao::confirmarCom(long long ultimoComandoDaPlanta) {
    if (ultimoComandoDaPlanta >= id_) {
        situacao_ = SituacaoComando::Confirmado;
    }
    return confirmado();
}

nlohmann::json ComandoAtuacao::paraContrato() const {
    return {{"versao", 1},
            {"sessao", sessao_},
            {"id", id_},
            {"atuadores", {{"bomba", atuacao_.bomba()}, {"aquecedor", atuacao_.aquecedor()}}}};
}

std::string ComandoAtuacao::textoSituacao(SituacaoComando situacao) {
    return situacao == SituacaoComando::Confirmado ? "confirmado" : "pendente";
}

SituacaoComando ComandoAtuacao::situacaoDoTexto(const std::string& texto) {
    if (texto == "pendente") {
        return SituacaoComando::Pendente;
    }
    if (texto == "confirmado") {
        return SituacaoComando::Confirmado;
    }
    throw std::invalid_argument("situacao de comando desconhecida: '" + texto + "'");
}
