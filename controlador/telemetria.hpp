#pragma once

#include <vector>

#include "alarme.hpp"
#include "aquisicao.hpp"
#include "vendor/nlohmann/json.hpp"

// Monta o documento de dados/telemetria.json (seção 4 do CONTRATO.md).
//
// Copia da aquisição validada os campos de origem (versao, sessao, ciclo,
// timestamp, leituras, atuadores, ultimo_comando, erro_comando, motivo_seguro)
// e acrescenta "alarmes". Em "atuadores" vai a atuação OBSERVADA na planta,
// nunca a atuação que o controlador vai solicitar.
//
// Cada alarme vira {"codigo", "mensagem", "severidade"}, na ordem recebida.
// Quem calcula os alarmes é o AvaliadorAlarmes; sem alarmes, a lista sai vazia.
class Telemetria {
public:
    static nlohmann::json montar(const Aquisicao& aquisicao, const std::vector<Alarme>& alarmes = {});
};
