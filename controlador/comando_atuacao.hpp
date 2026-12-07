#pragma once

#include <string>

#include "atuacao.hpp"
#include "vendor/nlohmann/json.hpp"

// Situação de um comando do ponto de vista do controlador.
// Pendente:   gravado em comando_planta.json, mas a planta ainda não informou o id em ultimo_comando.
// Confirmado: a planta informou ultimo_comando >= id, ou seja, aceitou este comando ou um posterior.
// Expirado:   o comando deixou de valer: ou a planta o aceitou e depois zerou os atuadores por falta
//             de comando novo (motivo_seguro "comando_expirado"), ou ele ficou pendente por
//             PRAZO_CICLOS ciclos sem ser aceito. Expirado é final.
enum class SituacaoComando { Pendente, Confirmado, Expirado };

// Command: a solicitação de atuação como objeto com identidade (sessão + id) e ciclo de vida.
//
// Quem "executa" o comando é a planta, em outro processo; por isso não há executar().
// A confirmação e a expiração chegam pelas aquisições seguintes.
// Pedido escrito (este objeto) != pedido aceito (ultimo_comando) != atuação observada (atuadores).
//
// Invariante: sessão não vazia, id >= 1 e ciclo de emissão >= 1 (o construtor lança std::invalid_argument).
class ComandoAtuacao {
public:
    // Prazo padrão da planta (--timeout-comando), contado em ciclos.
    static constexpr long long PRAZO_CICLOS = 5;

    ComandoAtuacao(std::string sessao, long long id, long long cicloEmissao, Atuacao atuacao,
                   SituacaoComando situacao = SituacaoComando::Pendente);

    const std::string& sessao() const { return sessao_; }
    long long id() const { return id_; }
    long long cicloEmissao() const { return cicloEmissao_; }
    const Atuacao& atuacao() const { return atuacao_; }
    SituacaoComando situacao() const { return situacao_; }
    bool confirmado() const { return situacao_ == SituacaoComando::Confirmado; }

    // Atualiza a situação com o que a planta informou em uma aquisição posterior:
    // - ultimo_comando >= id                       -> Confirmado;
    // - Confirmado, planta informa comando_expirado
    //   e ultimo_comando == id (nenhum posterior)  -> Expirado;
    // - Pendente e cicloAtual - cicloEmissao >= PRAZO_CICLOS -> Expirado.
    // Devolve a situação resultante.
    SituacaoComando acompanhar(long long ultimoComandoDaPlanta, long long cicloAtual, bool plantaInformouExpiracao);

    // Documento de dados/comando_planta.json (CONTRATO.md, seção 3).
    nlohmann::json paraContrato() const;

    // "pendente" / "confirmado" / "expirado", usados no estado e na telemetria.
    static std::string textoSituacao(SituacaoComando situacao);
    // Lança std::invalid_argument para texto desconhecido.
    static SituacaoComando situacaoDoTexto(const std::string& texto);

private:
    std::string sessao_;
    long long id_;
    long long cicloEmissao_;
    Atuacao atuacao_;
    SituacaoComando situacao_;
};
