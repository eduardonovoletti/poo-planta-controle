#include "avaliador_alarmes.hpp"

#include <set>
#include <stdexcept>
#include <string>
#include <utility>

AvaliadorAlarmes::AvaliadorAlarmes(std::vector<RegraLimite> regras) : regras_(std::move(regras)) {
    std::set<std::string> codigos;
    for (const RegraLimite& regra : regras_) {
        if (!codigos.insert(regra.codigo()).second) {
            throw std::invalid_argument("codigo de alarme repetido: " + regra.codigo());
        }
    }
}

AvaliadorAlarmes AvaliadorAlarmes::doCenario() {
    return AvaliadorAlarmes({
        RegraLimite("NIVEL_BAIXO", "nivel", Direcao::MenorOuIgual, 20.0, "critico",
                    "Nivel menor ou igual a 20 %: risco de a bomba trabalhar a seco"),
        RegraLimite("NIVEL_ALTO", "nivel", Direcao::MaiorOuIgual, 90.0, "critico",
                    "Nivel maior ou igual a 90 %: risco de transbordo"),
        RegraLimite("TEMP_ALTA", "temperatura", Direcao::MaiorOuIgual, 50.0, "aviso",
                    "Temperatura maior ou igual a 50 C: aquecimento excessivo"),
    });
}

std::vector<Alarme> AvaliadorAlarmes::avaliar(const Aquisicao& aquisicao) const {
    std::vector<Alarme> ativos;
    for (const RegraLimite& regra : regras_) {
        if (std::optional<Alarme> alarme = regra.avaliar(aquisicao)) {
            ativos.push_back(*alarme);
        }
    }
    return ativos;
}
