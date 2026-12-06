#pragma once

#include <filesystem>
#include <optional>
#include <string>

// Resultado de uma chamada a processarCiclo().
enum class ResultadoCiclo {
    Processado,  // aquisição nova: telemetria publicada
    Repetido     // mesma sessão/ciclo já processada por este objeto: nada foi gravado
};

// Coordena um ciclo do controlador, sem fazer o trabalho das partes:
//   LeitorAquisicao::ler(planta.json) -> Telemetria::montar -> ArquivoJson::gravarAtomico(telemetria.json)
//
// Falhas (ErroAquisicao na leitura, ErroArquivoJson na gravação) são propagadas
// para quem chamou decidir o que fazer; nesse caso nada é gravado, então a
// telemetria válida anterior continua no disco.
//
// Etapa 01: só aquisição e telemetria. Na etapa 02 o Controlador passa a ter a
// política (Strategy), o GerenciadorComandos (Command), os alarmes e o
// RepositorioEstado, que guardará a última sessão/ciclo entre execuções --uma-vez.
class Controlador {
public:
    explicit Controlador(std::filesystem::path dados);

    ResultadoCiclo processarCiclo();

    std::filesystem::path caminhoPlanta() const { return dados_ / "planta.json"; }
    std::filesystem::path caminhoTelemetria() const { return dados_ / "telemetria.json"; }

    // Identidade da última aquisição publicada por este objeto, se houver.
    const std::optional<std::string>& ultimaSessao() const { return ultimaSessao_; }
    const std::optional<long long>& ultimoCiclo() const { return ultimoCiclo_; }

private:
    std::filesystem::path dados_;
    std::optional<std::string> ultimaSessao_;
    std::optional<long long> ultimoCiclo_;
};
