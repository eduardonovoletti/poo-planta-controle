#pragma once

#include <string>

#include "atuacao.hpp"
#include "vendor/nlohmann/json.hpp"

// Situação de um comando do ponto de vista do controlador.
// Pendente: gravado em comando_planta.json, mas a planta ainda não informou o id em ultimo_comando.
// Confirmado: a planta informou ultimo_comando >= id, ou seja, aceitou este comando ou um posterior.
enum class SituacaoComando { Pendente, Confirmado };

// Command: a solicitação de atuação como objeto com identidade (sessão + id) e ciclo de vida.
//
// Quem "executa" o comando é a planta, em outro processo; por isso não há executar().
// A confirmação chega pelo ultimo_comando de uma aquisição posterior.
// Pedido escrito (este objeto) != pedido aceito (ultimo_comando) != atuação observada (atuadores).
//
// Invariante: sessão não vazia e id >= 1 (o construtor lança std::invalid_argument).
class ComandoAtuacao {
public:
    ComandoAtuacao(std::string sessao, long long id, Atuacao atuacao,
                   SituacaoComando situacao = SituacaoComando::Pendente);

    const std::string& sessao() const { return sessao_; }
    long long id() const { return id_; }
    const Atuacao& atuacao() const { return atuacao_; }
    SituacaoComando situacao() const { return situacao_; }
    bool confirmado() const { return situacao_ == SituacaoComando::Confirmado; }

    // Confirma se a planta informou ultimo_comando >= id. Um comando confirmado
    // não volta a ficar pendente. Devolve se o comando está confirmado.
    bool confirmarCom(long long ultimoComandoDaPlanta);

    // Documento de dados/comando_planta.json (CONTRATO.md, seção 3).
    nlohmann::json paraContrato() const;

    // "pendente" / "confirmado", usados no arquivo de estado.
    static std::string textoSituacao(SituacaoComando situacao);
    // Lança std::invalid_argument para texto desconhecido.
    static SituacaoComando situacaoDoTexto(const std::string& texto);

private:
    std::string sessao_;
    long long id_;
    Atuacao atuacao_;
    SituacaoComando situacao_;
};
