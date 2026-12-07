#pragma once

#include <vector>

#include "alarme.hpp"
#include "aquisicao.hpp"

// Aplica uma lista de RegraLimite a uma aquisição e devolve os alarmes ativos,
// na ordem das regras. Não guarda estado entre ciclos: o mesmo dado gera os
// mesmos alarmes. Alarmes não alteram a atuação (quem decide é a política).
class AvaliadorAlarmes {
public:
    // Lança std::invalid_argument se dois códigos se repetirem.
    explicit AvaliadorAlarmes(std::vector<RegraLimite> regras);

    // Regras do cenário (CENARIO.md, seção 6):
    // NIVEL_BAIXO (nível <= 20 %, critico), NIVEL_ALTO (nível >= 90 %, critico),
    // TEMP_ALTA (temperatura >= 50 C, aviso).
    static AvaliadorAlarmes doCenario();

    std::vector<Alarme> avaliar(const Aquisicao& aquisicao) const;

    const std::vector<RegraLimite>& regras() const { return regras_; }

private:
    std::vector<RegraLimite> regras_;
};
