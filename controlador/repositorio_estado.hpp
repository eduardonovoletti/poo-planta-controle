#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "atuacao.hpp"
#include "comando_atuacao.hpp"

// O que o controlador precisa lembrar entre execuções --uma-vez.
// Estado inicial (tudo vazio): nada processado, nenhum comando, política sem memória.
struct EstadoControlador {
    std::optional<std::string> sessao;              // última sessão processada
    std::optional<long long> ciclo;                 // último ciclo processado nessa sessão
    std::optional<ComandoAtuacao> comando;          // último comando emitido (pendente ou confirmado)
    std::optional<std::string> politica;            // política que gerou a memória abaixo
    std::optional<Atuacao> memoriaPolitica;         // memória da política (liga-desliga: última decisão)
};

// Repository: isola onde e como o EstadoControlador é guardado.
// Arquivo: dados/controlador_estado.json, escrito somente pelo controlador.
//
// carregar() nunca derruba o controlador:
// - arquivo ausente -> estado inicial, sem aviso (primeira execução);
// - arquivo inválido (JSON quebrado, campo faltando ou extra, tipo errado, valor inválido)
//   -> estado inicial e aviso() com o motivo. O id do próximo comando continua correto,
//   porque o GerenciadorComandos também parte do ultimo_comando da planta.
// salvar() usa ArquivoJson::gravarAtomico e lança ErroArquivoJson se não conseguir gravar.
class RepositorioEstado {
public:
    explicit RepositorioEstado(std::filesystem::path arquivo);

    EstadoControlador carregar();
    void salvar(const EstadoControlador& estado) const;

    // Motivo pelo qual a última carga voltou ao estado inicial, se foi o caso.
    const std::optional<std::string>& aviso() const { return aviso_; }
    const std::filesystem::path& caminho() const { return arquivo_; }

private:
    std::filesystem::path arquivo_;
    std::optional<std::string> aviso_;
};
