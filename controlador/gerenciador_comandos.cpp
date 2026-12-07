#include "gerenciador_comandos.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

GerenciadorComandos::GerenciadorComandos(std::optional<ComandoAtuacao> ultimo) : ultimo_(std::move(ultimo)) {}

void GerenciadorComandos::observar(const Aquisicao& aquisicao) {
    if (ultimo_ && ultimo_->sessao() != aquisicao.sessao()) {
        ultimo_.reset();  // sessão nova: ids antigos não valem mais
    }
    if (ultimo_) {
        ultimo_->confirmarCom(aquisicao.ultimoComando());
    }
    sessaoObservada_ = aquisicao.sessao();
    ultimoComandoDaPlanta_ = aquisicao.ultimoComando();
    podeEmitir_ = true;
}

const ComandoAtuacao& GerenciadorComandos::emitir(const Atuacao& atuacao) {
    if (!sessaoObservada_) {
        throw std::logic_error("emitir() exige observar() uma aquisicao antes");
    }
    if (!podeEmitir_) {
        throw std::logic_error("ja foi emitido um comando para esta aquisicao");
    }
    const long long ultimoId = ultimo_ ? ultimo_->id() : 0;
    const long long proximoId = std::max(ultimoId, ultimoComandoDaPlanta_) + 1;
    ultimo_ = ComandoAtuacao(*sessaoObservada_, proximoId, atuacao);
    podeEmitir_ = false;
    return *ultimo_;
}
