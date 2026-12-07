#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "arquivo_json.hpp"
#include "controlador.hpp"
#include "leitor_aquisicao.hpp"
#include "opcoes_cli.hpp"

// O main só interpreta os argumentos, cria o Controlador e traduz o resultado
// em mensagem e código de retorno. A lógica fica nas classes, que são testadas
// sem este arquivo (o Makefile não liga main.o aos testes autorais).
//
// Códigos de retorno: 0 ok; 1 aquisição ou arquivo inválido; 2 argumentos inválidos.
namespace {

constexpr int RETORNO_OK = 0;
constexpr int RETORNO_AQUISICAO = 1;
constexpr int RETORNO_ARGUMENTOS = 2;

void informarCiclo(const Controlador& controlador, ResultadoCiclo resultado) {
    if (controlador.avisoEstado()) {
        std::cerr << "estado do controlador descartado (" << *controlador.avisoEstado()
                  << "); recomecando do estado inicial" << std::endl;
    }
    if (resultado == ResultadoCiclo::Repetido) {
        return;  // nada novo: o modo contínuo relê o mesmo ciclo várias vezes
    }
    std::cout << "telemetria publicada: sessao=" << *controlador.ultimaSessao()
              << " ciclo=" << *controlador.ultimoCiclo();
    for (const Alarme& alarme : controlador.alarmesPublicados()) {
        std::cout << " alarme=" << alarme.codigo();
    }
    std::cout << std::endl;

    if (resultado == ResultadoCiclo::Obsoleta) {
        std::cerr << "aquisicao obsoleta (idade " << controlador.idadeUltimaAquisicao().count()
                  << " ms > 3000 ms): comando nao emitido" << std::endl;
        if (controlador.ultimoComando()) {
            std::cerr << "ultimo comando: id=" << controlador.ultimoComando()->id() << " situacao="
                      << ComandoAtuacao::textoSituacao(controlador.ultimoComando()->situacao()) << std::endl;
        }
        return;
    }
    const ComandoAtuacao& comando = *controlador.ultimoComando();
    std::cout << "comando emitido: id=" << comando.id() << " bomba=" << comando.atuacao().bomba()
              << " aquecedor=" << comando.atuacao().aquecedor()
              << " politica=" << controlador.politica().nome() << std::endl;
}

// Uma tentativa de ciclo. Mensagens normais vão para std::cout; diagnósticos, para std::cerr.
int executarCiclo(Controlador& controlador) {
    try {
        informarCiclo(controlador, controlador.processarCiclo());
        return RETORNO_OK;
    } catch (const ErroAquisicao& erro) {
        std::cerr << "aquisicao indisponivel: " << erro.what() << std::endl;
    } catch (const ErroArquivoJson& erro) {
        std::cerr << "falha ao gravar arquivo de saida: " << erro.what() << std::endl;
    }
    return RETORNO_AQUISICAO;
}

}  // namespace

int main(int argc, char* argv[]) {
    OpcoesCli opcoes;
    try {
        opcoes = OpcoesCli::interpretar(std::vector<std::string>(argv + 1, argv + argc));
    } catch (const ErroArgumentos& erro) {
        std::cerr << "erro: " << erro.what() << '\n' << OpcoesCli::textoDeAjuda();
        return RETORNO_ARGUMENTOS;
    }
    if (opcoes.ajuda) {
        std::cout << OpcoesCli::textoDeAjuda();
        return RETORNO_OK;
    }

    Controlador controlador(opcoes.dados, PoliticaControle::criar(opcoes.politica));
    if (opcoes.umaVez) {
        return executarCiclo(controlador);
    }

    // Modo contínuo: relê o planta.json a cada intervalo. Ciclos repetidos não
    // são republicados e erros não encerram o programa (encerre com Ctrl+C).
    std::cout << "controlador em execucao continua em " << opcoes.dados.string()
              << " com politica " << opcoes.politica << " (Ctrl+C para encerrar)" << std::endl;
    while (true) {
        executarCiclo(controlador);
        std::this_thread::sleep_for(std::chrono::milliseconds(opcoes.intervaloMs));
    }
}
