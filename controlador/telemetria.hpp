#pragma once

#include <optional>
#include <vector>

#include "alarme.hpp"
#include "aquisicao.hpp"
#include "comando_atuacao.hpp"
#include "vendor/nlohmann/json.hpp"

// Monta o documento de dados/telemetria.json (seção 4 do CONTRATO.md).
//
// Copia da aquisição validada os campos de origem (versao, sessao, ciclo,
// timestamp, leituras, atuadores, ultimo_comando, erro_comando, motivo_seguro)
// e acrescenta "alarmes" e "comando_solicitado".
//
// "atuadores" é a atuação OBSERVADA na planta. A atuação SOLICITADA vai em outro
// campo, como o contrato exige:
//   "comando_solicitado": {"id", "ciclo_emissao", "atuadores": {"bomba", "aquecedor"},
//                          "situacao": "pendente" | "confirmado" | "expirado"} | null
// É o último comando do controlador depois deste ciclo. O supervisório compara o id
// com "ultimo_comando" para mostrar a confirmação: a planta confirma o id no ciclo seguinte.
//
// Cada alarme vira {"codigo", "mensagem", "severidade"}, na ordem recebida.
class Telemetria {
public:
    static nlohmann::json montar(const Aquisicao& aquisicao, const std::vector<Alarme>& alarmes = {},
                                 const std::optional<ComandoAtuacao>& comandoSolicitado = std::nullopt);
};
