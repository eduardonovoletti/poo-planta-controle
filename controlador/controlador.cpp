#include "controlador.hpp"

#include <stdexcept>
#include <utility>

#include "arquivo_json.hpp"
#include "gerenciador_comandos.hpp"
#include "leitor_aquisicao.hpp"
#include "politica_liga_desliga.hpp"
#include "telemetria.hpp"

namespace {

std::chrono::milliseconds idadeDe(const Aquisicao& aquisicao, Controlador::Instante agora) {
    const auto idade = std::chrono::duration_cast<std::chrono::milliseconds>(agora - aquisicao.instante());
    // Timestamp no futuro (relógio adiantado) conta como idade zero.
    return idade.count() < 0 ? std::chrono::milliseconds(0) : idade;
}

}  // namespace

Controlador::Controlador(std::filesystem::path dados)
    : Controlador(std::move(dados), std::make_unique<PoliticaLigaDesliga>()) {}

Controlador::Controlador(std::filesystem::path dados, std::unique_ptr<PoliticaControle> politica)
    : dados_(std::move(dados)),
      politica_(std::move(politica)),
      avaliador_(AvaliadorAlarmes::doCenario()),
      repositorio_(caminhoEstado()) {
    if (!politica_) {
        throw std::invalid_argument("o controlador precisa de uma politica");
    }
}

bool Controlador::obsoleta(const Aquisicao& aquisicao, Instante agora) {
    return idadeDe(aquisicao, agora) > LIMITE_OBSOLESCENCIA;
}

ResultadoCiclo Controlador::processarCiclo() { return processarCiclo(std::chrono::system_clock::now()); }

ResultadoCiclo Controlador::processarCiclo(Instante agora) {
    const Aquisicao aquisicao = LeitorAquisicao::ler(caminhoPlanta());

    const EstadoControlador estado = repositorio_.carregar();
    avisoEstado_ = repositorio_.aviso();
    if (estado.sessao && estado.ciclo && aquisicao.mesmaIdentidade(*estado.sessao, *estado.ciclo)) {
        ultimaSessao_ = estado.sessao;
        ultimoCiclo_ = estado.ciclo;
        ultimoComando_ = estado.comando;
        return ResultadoCiclo::Repetido;
    }

    // Sessão nova: a planta reiniciou, então ids e memória da política anteriores não valem mais.
    const bool mesmaSessao = estado.sessao == aquisicao.sessao();
    GerenciadorComandos gerenciador(mesmaSessao ? estado.comando : std::optional<ComandoAtuacao>());
    gerenciador.observar(aquisicao);
    // A memória só vale para a mesma política que a gravou (a política pode mudar entre execuções).
    const bool memoriaValida = mesmaSessao && estado.politica == politica_->nome();
    politica_->restaurar(memoriaValida ? estado.memoriaPolitica : std::optional<Atuacao>());

    // Decide em memória antes de gravar: a telemetria já sai com o comando deste ciclo.
    const bool velha = obsoleta(aquisicao, agora);
    if (!velha) {
        gerenciador.emitir(politica_->decidir(aquisicao));
    }
    const std::vector<Alarme> alarmes = avaliador_.avaliar(aquisicao);

    ArquivoJson::gravarAtomico(caminhoTelemetria(), Telemetria::montar(aquisicao, alarmes, gerenciador.ultimo()));
    if (!velha) {
        ArquivoJson::gravarAtomico(caminhoComando(), gerenciador.ultimo()->paraContrato());
    }

    EstadoControlador novo;
    novo.sessao = aquisicao.sessao();
    novo.ciclo = aquisicao.ciclo();
    novo.comando = gerenciador.ultimo();
    novo.politica = politica_->nome();
    novo.memoriaPolitica = politica_->memoria();
    repositorio_.salvar(novo);

    // Só depois de tudo gravado o objeto registra o ciclo como processado.
    ultimaSessao_ = novo.sessao;
    ultimoCiclo_ = novo.ciclo;
    ultimoComando_ = novo.comando;
    alarmes_ = alarmes;
    idade_ = idadeDe(aquisicao, agora);
    return velha ? ResultadoCiclo::Obsoleta : ResultadoCiclo::Processado;
}
