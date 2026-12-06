#include "controlador.hpp"

#include <utility>

#include "arquivo_json.hpp"
#include "leitor_aquisicao.hpp"
#include "telemetria.hpp"

Controlador::Controlador(std::filesystem::path dados) : dados_(std::move(dados)) {}

ResultadoCiclo Controlador::processarCiclo() {
    const Aquisicao aquisicao = LeitorAquisicao::ler(caminhoPlanta());

    if (ultimaSessao_ && ultimoCiclo_ && aquisicao.mesmaIdentidade(*ultimaSessao_, *ultimoCiclo_)) {
        return ResultadoCiclo::Repetido;
    }

    ArquivoJson::gravarAtomico(caminhoTelemetria(), Telemetria::montar(aquisicao));

    // Só registra a identidade depois de publicar: se a gravação falhar,
    // a próxima chamada tenta de novo a mesma aquisição.
    ultimaSessao_ = aquisicao.sessao();
    ultimoCiclo_ = aquisicao.ciclo();
    return ResultadoCiclo::Processado;
}
