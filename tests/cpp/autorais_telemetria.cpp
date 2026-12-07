// Testes autorais de Telemetria::montar.

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "leitor_aquisicao.hpp"
#include "telemetria.hpp"

using nlohmann::json;

namespace {

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

json documentoValido() {
    return json::parse(R"({
        "versao": 1, "sessao": "124d7959", "ciclo": 3, "timestamp": "2026-12-03T21:18:19Z",
        "leituras": [
            {"tag": "LT-01", "tipo": "nivel", "valor": 47.004, "unidade": "%", "status": "operando"},
            {"tag": "TT-01", "tipo": "temperatura", "valor": 24.25, "unidade": "C", "status": "operando"}
        ],
        "atuadores": {"bomba": 75.0, "aquecedor": 20.0},
        "ultimo_comando": 4, "erro_comando": "arquivo de comando ausente",
        "motivo_seguro": "sem_arquivo"
    })");
}

const char* const CAMPOS_DE_ORIGEM[] = {"versao",    "sessao",         "ciclo",
                                        "timestamp", "leituras",       "atuadores",
                                        "ultimo_comando", "erro_comando", "motivo_seguro"};

// Caso comum: cada campo de origem chega à telemetria com o mesmo valor do planta.json.
void testaPreservaCamposDeOrigem() {
    const json origem = documentoValido();
    const json saida = Telemetria::montar(LeitorAquisicao::converter(origem));
    for (const char* campo : CAMPOS_DE_ORIGEM) {
        verificar(saida.at(campo) == origem.at(campo),
                  std::string("campo perdeu o valor da origem: ") + campo);
    }
}

// Caso comum: atuadores são os observados na planta (75 e 20), não uma decisão nova.
void testaAtuadoresSaoOsObservados() {
    const json saida = Telemetria::montar(LeitorAquisicao::converter(documentoValido()));
    verificar(saida.at("atuadores") == json{{"bomba", 75.0}, {"aquecedor", 20.0}},
              "telemetria deve publicar a atuacao observada");
}

// Fronteira: sem alarmes ativos, a lista existe e está vazia.
void testaAlarmesExistemVazios() {
    const json saida = Telemetria::montar(LeitorAquisicao::converter(documentoValido()));
    verificar(saida.at("alarmes").is_array() && saida.at("alarmes").empty(),
              "alarmes deve ser uma lista vazia");
    verificar(saida.size() == 10, "telemetria deve ter os 9 campos de origem mais alarmes");
}

// Caso comum: cada alarme vira um objeto com codigo, mensagem e severidade, na ordem recebida.
void testaAlarmesSaoPublicados() {
    const std::vector<Alarme> alarmes = {Alarme("NIVEL_BAIXO", "Nivel baixo", "critico"),
                                         Alarme("TEMP_ALTA", "Temperatura alta", "aviso")};
    const json saida = Telemetria::montar(LeitorAquisicao::converter(documentoValido()), alarmes);
    const json esperado = json::array(
        {{{"codigo", "NIVEL_BAIXO"}, {"mensagem", "Nivel baixo"}, {"severidade", "critico"}},
         {{"codigo", "TEMP_ALTA"}, {"mensagem", "Temperatura alta"}, {"severidade", "aviso"}}});
    verificar(saida.at("alarmes") == esperado, "alarmes devem ser publicados com os tres campos, em ordem");
    verificar(saida.at("atuadores") == json{{"bomba", 75.0}, {"aquecedor", 20.0}},
              "alarmes nao alteram a atuacao observada");
}

// Fronteira: null em erro_comando e motivo_seguro continua null (não vira texto vazio).
void testaNulosContinuamNulos() {
    json origem = documentoValido();
    origem["erro_comando"] = nullptr;
    origem["motivo_seguro"] = nullptr;
    const json saida = Telemetria::montar(LeitorAquisicao::converter(origem));
    verificar(saida.at("erro_comando").is_null(), "erro_comando null deve continuar null");
    verificar(saida.at("motivo_seguro").is_null(), "motivo_seguro null deve continuar null");
}

}  // namespace

int main() {
    try {
        testaPreservaCamposDeOrigem();
        testaAtuadoresSaoOsObservados();
        testaAlarmesExistemVazios();
        testaAlarmesSaoPublicados();
        testaNulosContinuamNulos();
        std::cout << "OK: Telemetria - preserva a origem, atuadores observados, alarmes vazios, alarmes publicados e nulos\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: Telemetria - " << erro.what() << '\n';
        return 1;
    }
}
