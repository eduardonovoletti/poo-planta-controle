#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

// Argumentos digitados de forma errada (código de retorno 2 no main).
class ErroArgumentos : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};

// Opções da linha de comando:
//   controlador --dados DIR [--uma-vez] [--intervalo-ms N] [--politica liga-desliga|proporcional]
//   controlador --ajuda
struct OpcoesCli {
    std::filesystem::path dados;
    bool umaVez = false;
    int intervaloMs = 500;  // pausa entre leituras no modo contínuo
    std::string politica = "liga-desliga";  // um dos PoliticaControle::nomesValidos()
    bool ajuda = false;

    static constexpr int INTERVALO_MINIMO_MS = 50;
    static constexpr int INTERVALO_MAXIMO_MS = 60000;

    // Interpreta os argumentos (sem o nome do programa).
    // Lança ErroArgumentos para opção desconhecida, valor faltando ou inválido,
    // ou --dados ausente (exceto com --ajuda).
    static OpcoesCli interpretar(const std::vector<std::string>& argumentos);

    static std::string textoDeAjuda();
};
