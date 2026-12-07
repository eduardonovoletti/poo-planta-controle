#include "politica_controle.hpp"

#include <stdexcept>

#include "politica_liga_desliga.hpp"
#include "politica_proporcional.hpp"

std::unique_ptr<PoliticaControle> PoliticaControle::criar(const std::string& nome) {
    if (nome == "liga-desliga") {
        return std::make_unique<PoliticaLigaDesliga>();
    }
    if (nome == "proporcional") {
        return std::make_unique<PoliticaProporcional>();
    }
    throw std::invalid_argument("politica desconhecida: '" + nome + "'");
}

const std::vector<std::string>& PoliticaControle::nomesValidos() {
    static const std::vector<std::string> nomes = {"liga-desliga", "proporcional"};
    return nomes;
}
