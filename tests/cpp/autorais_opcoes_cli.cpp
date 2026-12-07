// Testes autorais de OpcoesCli::interpretar.

#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "opcoes_cli.hpp"

namespace {

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

void verificarRecusa(const std::vector<std::string>& argumentos, const std::string& caso) {
    try {
        OpcoesCli::interpretar(argumentos);
    } catch (const ErroArgumentos&) {
        return;
    }
    throw std::runtime_error("deveria recusar argumentos: " + caso);
}

// Caso comum: a forma usada pelos testes do professor.
void testaFormaDoContrato() {
    const OpcoesCli o = OpcoesCli::interpretar({"--dados", "dados", "--uma-vez"});
    verificar(o.dados == "dados", "--dados deve guardar o diretorio");
    verificar(o.umaVez, "--uma-vez deve ser reconhecido");
    verificar(!o.ajuda, "ajuda nao foi pedida");

    const OpcoesCli invertida = OpcoesCli::interpretar({"--uma-vez", "--dados", "/tmp/x"});
    verificar(invertida.dados == "/tmp/x" && invertida.umaVez, "ordem das opcoes nao deve importar");
}

// Caso comum: sem --uma-vez é o modo contínuo, com o intervalo padrão.
void testaModoContinuoPadrao() {
    const OpcoesCli o = OpcoesCli::interpretar({"--dados", "dados"});
    verificar(!o.umaVez, "sem --uma-vez o modo deve ser continuo");
    verificar(o.intervaloMs == 500, "intervalo padrao deve ser 500 ms");
}

// Fronteira: limites do intervalo aceitos; logo fora deles, recusados.
void testaLimitesDoIntervalo() {
    verificar(OpcoesCli::interpretar({"--dados", "d", "--intervalo-ms", "50"}).intervaloMs == 50,
              "50 ms deve ser aceito");
    verificar(OpcoesCli::interpretar({"--dados", "d", "--intervalo-ms", "60000"}).intervaloMs == 60000,
              "60000 ms deve ser aceito");
    verificarRecusa({"--dados", "d", "--intervalo-ms", "49"}, "intervalo 49");
    verificarRecusa({"--dados", "d", "--intervalo-ms", "60001"}, "intervalo 60001");
}

// Falha: argumentos faltando, desconhecidos ou mal formados.
void testaArgumentosInvalidos() {
    verificarRecusa({}, "sem argumentos");
    verificarRecusa({"--uma-vez"}, "sem --dados");
    verificarRecusa({"--dados"}, "--dados sem valor");
    verificarRecusa({"--dados", ""}, "--dados vazio");
    verificarRecusa({"--dados", "d", "--rapido"}, "opcao desconhecida");
    verificarRecusa({"--dados", "d", "--intervalo-ms"}, "intervalo sem valor");
    verificarRecusa({"--dados", "d", "--intervalo-ms", "abc"}, "intervalo nao numerico");
    verificarRecusa({"--dados", "d", "--intervalo-ms", "100ms"}, "intervalo com sufixo");
}

// Caso comum e falha: --politica aceita só os nomes conhecidos; o padrão é liga-desliga.
void testaPolitica() {
    verificar(OpcoesCli::interpretar({"--dados", "d"}).politica == "liga-desliga", "padrao deve ser liga-desliga");
    verificar(OpcoesCli::interpretar({"--dados", "d", "--politica", "proporcional"}).politica == "proporcional",
              "--politica proporcional deve ser aceita");
    verificar(OpcoesCli::interpretar({"--politica", "liga-desliga", "--dados", "d", "--uma-vez"}).politica ==
                  "liga-desliga",
              "--politica liga-desliga deve ser aceita em qualquer posicao");
    verificarRecusa({"--dados", "d", "--politica"}, "politica sem nome");
    verificarRecusa({"--dados", "d", "--politica", "pid"}, "politica desconhecida");
    verificarRecusa({"--dados", "d", "--politica", "Proporcional"}, "politica com maiuscula");
}

// Fronteira: --ajuda dispensa --dados.
void testaAjudaDispensaDados() {
    verificar(OpcoesCli::interpretar({"--ajuda"}).ajuda, "--ajuda deve ser aceito sozinho");
}

}  // namespace

int main() {
    try {
        testaFormaDoContrato();
        testaModoContinuoPadrao();
        testaLimitesDoIntervalo();
        testaArgumentosInvalidos();
        testaPolitica();
        testaAjudaDispensaDados();
        std::cout << "OK: OpcoesCli - forma do contrato, modo continuo, limites do intervalo, "
                     "argumentos invalidos, politica e ajuda\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: OpcoesCli - " << erro.what() << '\n';
        return 1;
    }
}
