#include "telemetria.hpp"

using nlohmann::json;

namespace {

json textoOuNulo(const std::optional<std::string>& valor) {
    return valor ? json(*valor) : json(nullptr);
}

}  // namespace

json Telemetria::montar(const Aquisicao& aquisicao, const std::vector<Alarme>& alarmes,
                        const std::optional<ComandoAtuacao>& comandoSolicitado) {
    json comando = nullptr;
    if (comandoSolicitado) {
        comando = {{"id", comandoSolicitado->id()},
                   {"ciclo_emissao", comandoSolicitado->cicloEmissao()},
                   {"atuadores",
                    {{"bomba", comandoSolicitado->atuacao().bomba()},
                     {"aquecedor", comandoSolicitado->atuacao().aquecedor()}}},
                   {"situacao", ComandoAtuacao::textoSituacao(comandoSolicitado->situacao())}};
    }

    json listaAlarmes = json::array();
    for (const Alarme& alarme : alarmes) {
        listaAlarmes.push_back(
            {{"codigo", alarme.codigo()}, {"mensagem", alarme.mensagem()}, {"severidade", alarme.severidade()}});
    }

    json leituras = json::array();
    for (const Medicao& m : aquisicao.medicoes()) {
        leituras.push_back({{"tag", m.tag()},
                            {"tipo", m.tipo()},
                            {"valor", m.valor()},
                            {"unidade", m.unidade()},
                            {"status", m.status()}});
    }

    return {{"versao", aquisicao.versao()},
            {"sessao", aquisicao.sessao()},
            {"ciclo", aquisicao.ciclo()},
            {"timestamp", aquisicao.timestamp()},
            {"leituras", leituras},
            {"atuadores",
             {{"bomba", aquisicao.atuadores().bomba()},
              {"aquecedor", aquisicao.atuadores().aquecedor()}}},
            {"ultimo_comando", aquisicao.ultimoComando()},
            {"erro_comando", textoOuNulo(aquisicao.erroComando())},
            {"motivo_seguro", textoOuNulo(aquisicao.motivoSeguro())},
            {"alarmes", listaAlarmes},
            {"comando_solicitado", comando}};
}
