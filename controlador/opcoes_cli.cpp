#include "opcoes_cli.hpp"

#include <algorithm>
#include <cstddef>

#include "politica_controle.hpp"

namespace {

int lerIntervalo(const std::string& texto) {
    std::size_t usados = 0;
    int valor = 0;
    try {
        valor = std::stoi(texto, &usados);
    } catch (const std::exception&) {
        throw ErroArgumentos("--intervalo-ms precisa de um inteiro: '" + texto + "'");
    }
    if (usados != texto.size()) {
        throw ErroArgumentos("--intervalo-ms precisa de um inteiro: '" + texto + "'");
    }
    if (valor < OpcoesCli::INTERVALO_MINIMO_MS || valor > OpcoesCli::INTERVALO_MAXIMO_MS) {
        throw ErroArgumentos("--intervalo-ms deve estar entre 50 e 60000");
    }
    return valor;
}

}  // namespace

OpcoesCli OpcoesCli::interpretar(const std::vector<std::string>& argumentos) {
    OpcoesCli opcoes;
    bool temDados = false;
    for (std::size_t i = 0; i < argumentos.size(); ++i) {
        const std::string& atual = argumentos[i];
        const bool temProximo = i + 1 < argumentos.size();
        if (atual == "--ajuda") {
            opcoes.ajuda = true;
        } else if (atual == "--uma-vez") {
            opcoes.umaVez = true;
        } else if (atual == "--dados") {
            if (!temProximo || argumentos[i + 1].empty()) {
                throw ErroArgumentos("--dados precisa de um diretorio");
            }
            opcoes.dados = argumentos[++i];
            temDados = true;
        } else if (atual == "--intervalo-ms") {
            if (!temProximo) {
                throw ErroArgumentos("--intervalo-ms precisa de um valor");
            }
            opcoes.intervaloMs = lerIntervalo(argumentos[++i]);
        } else if (atual == "--politica") {
            if (!temProximo) {
                throw ErroArgumentos("--politica precisa de um nome");
            }
            const std::vector<std::string>& validos = PoliticaControle::nomesValidos();
            if (std::find(validos.begin(), validos.end(), argumentos[i + 1]) == validos.end()) {
                throw ErroArgumentos("politica desconhecida: '" + argumentos[i + 1] +
                                     "' (use liga-desliga ou proporcional)");
            }
            opcoes.politica = argumentos[++i];
        } else {
            throw ErroArgumentos("opcao desconhecida: '" + atual + "'");
        }
    }
    if (!temDados && !opcoes.ajuda) {
        throw ErroArgumentos("informe --dados DIRETORIO");
    }
    return opcoes;
}

std::string OpcoesCli::textoDeAjuda() {
    return "Uso: controlador --dados DIRETORIO [--uma-vez] [--intervalo-ms N] [--politica NOME]\n"
           "  --dados DIR        pasta com planta.json; telemetria.json, comando_planta.json e\n"
           "                     controlador_estado.json sao gravados nela\n"
           "  --uma-vez          processa uma aquisicao e encerra\n"
           "  --intervalo-ms N   pausa entre leituras no modo continuo (50 a 60000, padrao 500)\n"
           "  --politica NOME    liga-desliga (padrao) ou proporcional\n"
           "Retorno: 0 ok; 1 aquisicao ou arquivo invalido; 2 argumentos invalidos.\n";
}
