// Testes autorais do Command (etapa 02): ComandoAtuacao e GerenciadorComandos.

#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

#include "gerenciador_comandos.hpp"
#include "leitor_aquisicao.hpp"

using nlohmann::json;

namespace {

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

template <typename Excecao>
void verificarRecusa(const std::function<void()>& acao, const std::string& caso) {
    try {
        acao();
    } catch (const Excecao&) {
        return;
    }
    throw std::runtime_error("deveria recusar: " + caso);
}

Aquisicao aquisicao(const std::string& sessao, long long ciclo, long long ultimoComando) {
    return LeitorAquisicao::converter({
        {"versao", 1},
        {"sessao", sessao},
        {"ciclo", ciclo},
        {"timestamp", "2026-12-06T20:00:00Z"},
        {"leituras",
         {{{"tag", "LT-01"}, {"tipo", "nivel"}, {"valor", 50.0}, {"unidade", "%"}, {"status", "operando"}},
          {{"tag", "TT-01"}, {"tipo", "temperatura"}, {"valor", 25.0}, {"unidade", "C"}, {"status", "operando"}}}},
        {"atuadores", {{"bomba", 0.0}, {"aquecedor", 0.0}}},
        {"ultimo_comando", ultimoComando},
        {"erro_comando", nullptr},
        {"motivo_seguro", nullptr},
    });
}

// Caso comum: o documento segue o contrato (versao, sessao, id, atuadores com bomba e aquecedor).
void testaDocumentoDoContrato() {
    const ComandoAtuacao comando("s1", 7, Atuacao(75.0, 20.0));
    const json esperado = {{"versao", 1},
                           {"sessao", "s1"},
                           {"id", 7},
                           {"atuadores", {{"bomba", 75.0}, {"aquecedor", 20.0}}}};
    verificar(comando.paraContrato() == esperado, "documento de comando fora do contrato");
    verificar(comando.paraContrato().at("id").is_number_integer(), "id deve ser inteiro JSON");
    verificar(comando.situacao() == SituacaoComando::Pendente, "comando novo deve estar pendente");
}

// Fronteira: confirma só com ultimo_comando >= id; confirmado não volta a pendente.
void testaConfirmacao() {
    ComandoAtuacao comando("s1", 7, Atuacao(75.0, 20.0));
    verificar(!comando.confirmarCom(6), "ultimo_comando 6 nao confirma o id 7");
    verificar(comando.confirmarCom(7), "ultimo_comando 7 confirma o id 7");
    verificar(comando.confirmarCom(0), "comando confirmado nao volta a ficar pendente");

    ComandoAtuacao outro("s1", 7, Atuacao(0.0, 0.0));
    verificar(outro.confirmarCom(9), "ultimo_comando 9 (posterior) tambem confirma o id 7");
}

// Falha: identidade inválida e situação desconhecida são recusadas.
void testaComandoInvalido() {
    verificarRecusa<std::invalid_argument>([] { ComandoAtuacao("s1", 0, Atuacao(0.0, 0.0)); }, "id 0");
    verificarRecusa<std::invalid_argument>([] { ComandoAtuacao("s1", -3, Atuacao(0.0, 0.0)); }, "id negativo");
    verificarRecusa<std::invalid_argument>([] { ComandoAtuacao("", 1, Atuacao(0.0, 0.0)); }, "sessao vazia");
    verificarRecusa<std::invalid_argument>([] { ComandoAtuacao::situacaoDoTexto("PENDENTE"); }, "situacao em maiusculas");
    verificar(ComandoAtuacao::situacaoDoTexto(ComandoAtuacao::textoSituacao(SituacaoComando::Confirmado)) ==
                  SituacaoComando::Confirmado,
              "texto da situacao deve ir e voltar");
}

// Caso comum: ids crescentes e confirmação pela aquisição seguinte.
void testaSequenciaDeComandos() {
    GerenciadorComandos gerenciador;
    gerenciador.observar(aquisicao("s1", 1, 0));
    verificar(gerenciador.emitir(Atuacao(100.0, 100.0)).id() == 1, "primeiro id da sessao deve ser 1");

    gerenciador.observar(aquisicao("s1", 2, 1));
    verificar(gerenciador.ultimo()->confirmado(), "ultimo_comando 1 deve confirmar o id 1");
    const ComandoAtuacao& segundo = gerenciador.emitir(Atuacao(0.0, 50.0));
    verificar(segundo.id() == 2 && !segundo.confirmado(), "segundo comando deve ter id 2 e estar pendente");

    gerenciador.observar(aquisicao("s1", 3, 1));  // planta ainda não aplicou o 2
    verificar(!gerenciador.ultimo()->confirmado(), "ultimo_comando 1 nao confirma o id 2");
    verificar(gerenciador.emitir(Atuacao(0.0, 50.0)).id() == 3, "o id seguinte deve ser 3");
}

// Falha: no máximo um comando por aquisição, e nenhum sem aquisição observada.
void testaUmComandoPorAquisicao() {
    GerenciadorComandos gerenciador;
    verificarRecusa<std::logic_error>([&] { gerenciador.emitir(Atuacao(0.0, 0.0)); }, "emitir sem observar");
    gerenciador.observar(aquisicao("s1", 1, 0));
    gerenciador.emitir(Atuacao(0.0, 0.0));
    verificarRecusa<std::logic_error>([&] { gerenciador.emitir(Atuacao(10.0, 0.0)); }, "segundo comando no mesmo ciclo");
    verificar(gerenciador.ultimo()->id() == 1, "a recusa nao pode alterar o ultimo comando");
}

// Sessão nova: o comando e os ids da sessão anterior são descartados.
void testaSessaoNovaRecomeca() {
    GerenciadorComandos gerenciador(ComandoAtuacao("antiga", 7, Atuacao(100.0, 0.0)));
    gerenciador.observar(aquisicao("nova", 1, 0));
    verificar(!gerenciador.ultimo().has_value(), "sessao nova deve descartar o comando antigo");
    const ComandoAtuacao& comando = gerenciador.emitir(Atuacao(100.0, 0.0));
    verificar(comando.id() == 1 && comando.sessao() == "nova", "sessao nova deve recomecar no id 1");
}

// Reconciliação ao reiniciar: o id novo é maior que o salvo e que o aceito pela planta.
void testaReconciliacaoDoId() {
    GerenciadorComandos pendenteSalvo(ComandoAtuacao("s1", 7, Atuacao(100.0, 0.0)));
    pendenteSalvo.observar(aquisicao("s1", 20, 3));
    verificar(!pendenteSalvo.ultimo()->confirmado(), "id 7 com ultimo_comando 3 continua pendente");
    verificar(pendenteSalvo.emitir(Atuacao(0.0, 0.0)).id() == 8, "com 7 salvo e 3 aceito, o proximo e 8");

    GerenciadorComandos estadoAtrasado(ComandoAtuacao("s1", 2, Atuacao(100.0, 0.0)));
    estadoAtrasado.observar(aquisicao("s1", 20, 9));
    verificar(estadoAtrasado.emitir(Atuacao(0.0, 0.0)).id() == 10, "com 2 salvo e 9 aceito, o proximo e 10");

    GerenciadorComandos semEstado;
    semEstado.observar(aquisicao("s1", 20, 4));
    verificar(semEstado.emitir(Atuacao(0.0, 0.0)).id() == 5, "sem estado salvo, parte do ultimo_comando + 1");
}

}  // namespace

int main() {
    try {
        testaDocumentoDoContrato();
        testaConfirmacao();
        testaComandoInvalido();
        testaSequenciaDeComandos();
        testaUmComandoPorAquisicao();
        testaSessaoNovaRecomeca();
        testaReconciliacaoDoId();
        std::cout << "OK: Comandos - documento do contrato, confirmacao, comando invalido, sequencia de ids, "
                     "um comando por aquisicao, sessao nova e reconciliacao do id\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: Comandos - " << erro.what() << '\n';
        return 1;
    }
}
