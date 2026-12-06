#pragma once

#include "aquisicao.hpp"
#include "vendor/nlohmann/json.hpp"

// Monta o documento de dados/telemetria.json (seção 4 do CONTRATO.md).
//
// Copia da aquisição validada os campos de origem (versao, sessao, ciclo,
// timestamp, leituras, atuadores, ultimo_comando, erro_comando, motivo_seguro)
// e acrescenta "alarmes". Em "atuadores" vai a atuação OBSERVADA na planta,
// nunca a atuação que o controlador vai solicitar.
//
// Nesta etapa a lista de alarmes é sempre vazia; as regras de alarme
// (RegraLimite / AvaliadorAlarmes) entram na etapa 02.
class Telemetria {
public:
    static nlohmann::json montar(const Aquisicao& aquisicao);
};
