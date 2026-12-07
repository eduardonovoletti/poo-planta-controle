#pragma once

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "alarme.hpp"
#include "aquisicao.hpp"
#include "avaliador_alarmes.hpp"
#include "comando_atuacao.hpp"
#include "politica_controle.hpp"
#include "repositorio_estado.hpp"

// Resultado de uma chamada a processarCiclo().
enum class ResultadoCiclo {
    Processado,  // aquisição nova: telemetria publicada e comando emitido
    Obsoleta,    // aquisição nova, mas mais velha que 3 s: telemetria publicada, SEM comando
    Repetido     // mesma sessão/ciclo já processada (inclusive por outra execução): nada foi gravado
};

// Coordena um ciclo do controlador, sem fazer o trabalho das partes (CENARIO.md e ARQUITETURA.md):
//   1. LeitorAquisicao lê planta.json (falha -> ErroAquisicao, nada é gravado);
//   2. RepositorioEstado diz se a sessão/ciclo já foi processada -> Repetido;
//   3. GerenciadorComandos observa a aquisição (sessão nova descarta ids; confirma ou expira o último comando);
//   4. se a aquisição não está obsoleta, a PoliticaControle decide e o GerenciadorComandos emite;
//   5. AvaliadorAlarmes calcula os alarmes; telemetria (com o comando solicitado) e comando são gravados;
//   6. RepositorioEstado salva sessão/ciclo, último comando e memória da política.
//
// O estado é relido do arquivo em cada ciclo e só é salvo no fim. Se uma gravação
// falhar, nada do ciclo fica registrado e a próxima chamada refaz o mesmo ciclo com
// o mesmo estado, chegando ao mesmo id e à mesma decisão (o comando não é duplicado).
class Controlador {
public:
    using Instante = Aquisicao::Instante;

    // Idade máxima de uma aquisição para emitir comando (estrito: > 3 s é obsoleta).
    static constexpr std::chrono::seconds LIMITE_OBSOLESCENCIA{3};

    // Usa a política liga-desliga do cenário.
    explicit Controlador(std::filesystem::path dados);
    // Lança std::invalid_argument se a política for nula.
    Controlador(std::filesystem::path dados, std::unique_ptr<PoliticaControle> politica);

    // Processa usando o relógio do sistema.
    ResultadoCiclo processarCiclo();
    // Processa considerando "agora" como o instante informado (usado nos testes).
    ResultadoCiclo processarCiclo(Instante agora);

    std::filesystem::path caminhoPlanta() const { return dados_ / "planta.json"; }
    std::filesystem::path caminhoTelemetria() const { return dados_ / "telemetria.json"; }
    std::filesystem::path caminhoComando() const { return dados_ / "comando_planta.json"; }
    std::filesystem::path caminhoEstado() const { return dados_ / "controlador_estado.json"; }

    const PoliticaControle& politica() const { return *politica_; }

    // Informações do último ciclo processado ou reconhecido como repetido.
    const std::optional<std::string>& ultimaSessao() const { return ultimaSessao_; }
    const std::optional<long long>& ultimoCiclo() const { return ultimoCiclo_; }
    const std::optional<ComandoAtuacao>& ultimoComando() const { return ultimoComando_; }
    const std::vector<Alarme>& alarmesPublicados() const { return alarmes_; }
    // Idade da última aquisição nova (agora - timestamp, nunca negativa).
    std::chrono::milliseconds idadeUltimaAquisicao() const { return idade_; }
    // Aviso do RepositorioEstado na última carga (arquivo de estado inválido), se houver.
    const std::optional<std::string>& avisoEstado() const { return avisoEstado_; }

    // Regra de obsolescência isolada para teste.
    static bool obsoleta(const Aquisicao& aquisicao, Instante agora);

private:
    std::filesystem::path dados_;
    std::unique_ptr<PoliticaControle> politica_;
    AvaliadorAlarmes avaliador_;
    RepositorioEstado repositorio_;

    std::optional<std::string> ultimaSessao_;
    std::optional<long long> ultimoCiclo_;
    std::optional<ComandoAtuacao> ultimoComando_;
    std::vector<Alarme> alarmes_;
    std::chrono::milliseconds idade_{0};
    std::optional<std::string> avisoEstado_;
};
