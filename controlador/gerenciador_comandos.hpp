#pragma once

#include <optional>
#include <string>

#include "aquisicao.hpp"
#include "comando_atuacao.hpp"

// Ciclo de vida dos comandos de uma sessão da planta.
//
// Uso por aquisição nova: observar(aquisicao) e, se for emitir, emitir(atuacao).
// - Sessão diferente da do último comando: o comando e os ids antigos são descartados
//   (CONTRATO.md: uma nova sessão exige abandonar o ciclo e os ids anteriores).
// - Mesma sessão: o último comando é acompanhado (ComandoAtuacao::acompanhar): confirmado se
//   ultimo_comando >= id; expirado se a planta informar comando_expirado ou se ficar pendente
//   por ComandoAtuacao::PRAZO_CICLOS ciclos.
// - Próximo id = max(id do último comando, ultimo_comando da planta) + 1. Isso reconcilia
//   o id depois de reiniciar o controlador ou de perder o arquivo de estado: o id novo
//   é sempre maior que qualquer id que a planta já aceitou.
// - No máximo um comando por aquisição observada.
class GerenciadorComandos {
public:
    GerenciadorComandos() = default;

    // Recomeça a partir do último comando salvo (RepositorioEstado), se houver.
    explicit GerenciadorComandos(std::optional<ComandoAtuacao> ultimo);

    void observar(const Aquisicao& aquisicao);

    // Cria o próximo comando para a sessão observada. Lança std::logic_error se não
    // houve observar() antes ou se já foi emitido um comando para esta aquisição.
    const ComandoAtuacao& emitir(const Atuacao& atuacao);

    const std::optional<ComandoAtuacao>& ultimo() const { return ultimo_; }

private:
    std::optional<ComandoAtuacao> ultimo_;
    std::optional<std::string> sessaoObservada_;
    long long cicloObservado_ = 0;
    long long ultimoComandoDaPlanta_ = 0;
    bool podeEmitir_ = false;
};
