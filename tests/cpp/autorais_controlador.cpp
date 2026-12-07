// Testes autorais do Controlador.
// Etapa 01: aquisição -> telemetria. Etapa 02: comando, estado entre execuções,
// obsolescência, alarmes e políticas. Usam uma pasta temporária como diretório de dados
// e um "agora" escolhido, para não depender do relógio da máquina.

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "arquivo_json.hpp"
#include "controlador.hpp"
#include "leitor_aquisicao.hpp"
#include "politica_proporcional.hpp"

using nlohmann::json;
namespace fs = std::filesystem;

namespace {

const char* const TIMESTAMP = "2026-12-06T20:00:00Z";
// 1 s depois da aquisição: dado novo.
const Controlador::Instante AGORA = Aquisicao::converterTimestamp(TIMESTAMP) + std::chrono::seconds(1);

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

void verificarRecusa(const std::function<void()>& acao, const std::string& caso) {
    try {
        acao();
    } catch (const ErroAquisicao&) {
        return;
    }
    throw std::runtime_error("deveria lancar ErroAquisicao: " + caso);
}

json aquisicao(const std::string& sessao, long long ciclo, double nivel, long long ultimoComando = 0,
               double temperatura = 25.0, const std::string& motivoSeguro = "sem_arquivo") {
    return {{"versao", 1},
            {"sessao", sessao},
            {"ciclo", ciclo},
            {"timestamp", TIMESTAMP},
            {"leituras",
             {{{"tag", "LT-01"}, {"tipo", "nivel"}, {"valor", nivel}, {"unidade", "%"}, {"status", "operando"}},
              {{"tag", "TT-01"}, {"tipo", "temperatura"}, {"valor", temperatura}, {"unidade", "C"}, {"status", "operando"}}}},
            {"atuadores", {{"bomba", 0.0}, {"aquecedor", 0.0}}},
            {"ultimo_comando", ultimoComando},
            {"erro_comando", nullptr},
            {"motivo_seguro", motivoSeguro}};
}

class DiretorioDados {
public:
    DiretorioDados() {
        const auto marca = std::chrono::steady_clock::now().time_since_epoch().count();
        caminho_ = fs::temp_directory_path() / ("autorais_controlador_" + std::to_string(marca));
        fs::create_directories(caminho_);
    }
    ~DiretorioDados() {
        std::error_code ignorado;
        fs::remove_all(caminho_, ignorado);
    }
    const fs::path& caminho() const { return caminho_; }
    void publicarPlanta(const json& documento) const {
        ArquivoJson::gravarAtomico(caminho_ / "planta.json", documento);
    }
    void escreverPlantaBruta(const std::string& texto) const {
        std::ofstream(caminho_ / "planta.json", std::ios::binary) << texto;
    }
    json comando() const { return ArquivoJson::ler(caminho_ / "comando_planta.json"); }

private:
    fs::path caminho_;
};

// ---------------------------------------------------------------- etapa 01

// Caso comum: aquisição válida gera telemetria com a mesma origem e alarmes vazios.
void testaAquisicaoValidaPublicaTelemetria() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0));
    Controlador controlador(dir.caminho());
    verificar(controlador.processarCiclo(AGORA) == ResultadoCiclo::Processado, "primeiro ciclo deve ser processado");
    const json telemetria = ArquivoJson::ler(controlador.caminhoTelemetria());
    verificar(telemetria.at("sessao") == "s1" && telemetria.at("ciclo") == 1, "telemetria deve preservar a origem");
    verificar(telemetria.at("leituras").at(0).at("valor") == 50.0, "telemetria deve trazer a leitura");
    verificar(telemetria.at("alarmes") == json::array(), "nivel 50 e 25 C nao geram alarmes");
    verificar(controlador.ultimaSessao() == std::optional<std::string>("s1") &&
                  controlador.ultimoCiclo() == std::optional<long long>(1),
              "controlador deve registrar a identidade publicada");
}

// Releitura: o mesmo ciclo não é republicado; um ciclo novo e uma sessão nova são.
void testaRepeticaoECicloNovo() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0));
    Controlador controlador(dir.caminho());
    controlador.processarCiclo(AGORA);

    fs::remove(controlador.caminhoTelemetria());
    verificar(controlador.processarCiclo(AGORA) == ResultadoCiclo::Repetido, "mesmo ciclo deve ser Repetido");
    verificar(!fs::exists(controlador.caminhoTelemetria()), "ciclo repetido nao pode regravar a telemetria");

    dir.publicarPlanta(aquisicao("s1", 2, 52.0));
    verificar(controlador.processarCiclo(AGORA) == ResultadoCiclo::Processado, "ciclo novo deve ser processado");
    verificar(ArquivoJson::ler(controlador.caminhoTelemetria()).at("ciclo") == 2, "telemetria deve ir ao ciclo 2");

    dir.publicarPlanta(aquisicao("s2", 2, 40.0));  // planta reiniciada com o mesmo número de ciclo
    verificar(controlador.processarCiclo(AGORA) == ResultadoCiclo::Processado,
              "sessao nova com o mesmo ciclo deve ser processada");
    verificar(ArquivoJson::ler(controlador.caminhoTelemetria()).at("sessao") == "s2",
              "telemetria deve ir para a sessao nova");
}

// Falha: entrada inválida ou ausente lança erro e não grava telemetria, comando nem estado.
void testaEntradaInvalidaPreservaTelemetria() {
    DiretorioDados dir;
    Controlador controlador(dir.caminho());
    verificarRecusa([&] { controlador.processarCiclo(AGORA); }, "planta.json ausente");

    const json anterior = {{"anterior", true}};
    ArquivoJson::gravarAtomico(controlador.caminhoTelemetria(), anterior);
    for (const std::string texto : {"{", "null", "[]", "{}"}) {
        dir.escreverPlantaBruta(texto);
        verificarRecusa([&] { controlador.processarCiclo(AGORA); }, "documento '" + texto + "'");
        verificar(ArquivoJson::ler(controlador.caminhoTelemetria()) == anterior,
                  "entrada invalida nao pode sobrescrever a telemetria: '" + texto + "'");
    }
    verificar(!controlador.ultimoCiclo().has_value(), "falha nao pode registrar identidade");
    verificar(!fs::exists(controlador.caminhoComando()), "falha nao pode gerar comando");
    verificar(!fs::exists(controlador.caminhoEstado()), "falha nao pode gravar estado");
}

// Recuperação: depois de uma entrada inválida, a próxima aquisição válida é publicada.
void testaRecuperacaoAposArquivoInvalido() {
    DiretorioDados dir;
    Controlador controlador(dir.caminho());
    dir.escreverPlantaBruta("{\"versao\": 1, ");  // como um arquivo truncado
    verificarRecusa([&] { controlador.processarCiclo(AGORA); }, "arquivo truncado");
    dir.publicarPlanta(aquisicao("s1", 7, 61.0));
    verificar(controlador.processarCiclo(AGORA) == ResultadoCiclo::Processado, "deve recuperar apos arquivo invalido");
    verificar(ArquivoJson::ler(controlador.caminhoTelemetria()).at("ciclo") == 7, "telemetria deve ser a recuperada");
}

// ---------------------------------------------------------------- etapa 02

// Caso comum: aquisição nova gera um comando no formato do contrato e grava o estado.
void testaCicloEmiteComando() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0));  // abaixo das faixas: liga-desliga liga tudo
    Controlador controlador(dir.caminho());
    verificar(controlador.processarCiclo(AGORA) == ResultadoCiclo::Processado, "deve processar e emitir");
    const json esperado = {{"versao", 1},
                           {"sessao", "s1"},
                           {"id", 1},
                           {"atuadores", {{"bomba", 100.0}, {"aquecedor", 100.0}}}};
    verificar(dir.comando() == esperado, "comando_planta.json fora do esperado");
    const json estado = ArquivoJson::ler(controlador.caminhoEstado());
    verificar(estado.at("sessao") == "s1" && estado.at("ciclo") == 1 && estado.at("comando").at("id") == 1,
              "estado deve guardar sessao, ciclo e comando");
}

// Outra execução (--uma-vez) sobre o mesmo ciclo não gera comando novo: o estado está no arquivo.
void testaOutraExecucaoNaoRenovaComando() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0));
    Controlador(dir.caminho()).processarCiclo(AGORA);
    const json primeiro = dir.comando();

    Controlador outraExecucao(dir.caminho());
    verificar(outraExecucao.processarCiclo(AGORA) == ResultadoCiclo::Repetido,
              "outra execucao no mesmo ciclo deve ser Repetido");
    verificar(dir.comando() == primeiro, "comando nao pode mudar ao reler o mesmo ciclo");
    verificar(outraExecucao.ultimoComando() && outraExecucao.ultimoComando()->id() == 1,
              "o repetido deve informar o comando ja emitido");
}

// Ids crescentes e confirmação pelo ultimo_comando da aquisição seguinte.
void testaConfirmacaoEProximoId() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0, 0));
    Controlador(dir.caminho()).processarCiclo(AGORA);

    dir.publicarPlanta(aquisicao("s1", 2, 52.0, 1));  // planta confirmou o id 1
    Controlador segunda(dir.caminho());
    segunda.processarCiclo(AGORA);
    verificar(dir.comando().at("id") == 2, "segundo ciclo deve emitir o id 2");
    verificar(ArquivoJson::ler(segunda.caminhoEstado()).at("comando").at("situacao") == "pendente",
              "o id 2 acabou de ser emitido e esta pendente");

    dir.publicarPlanta(aquisicao("s1", 3, 54.0, 9));  // ultimo_comando maior que o salvo
    Controlador terceira(dir.caminho());
    terceira.processarCiclo(AGORA);
    verificar(dir.comando().at("id") == 10, "o id deve passar do ultimo_comando aceito pela planta");
}

// Fronteira da obsolescência: 3 s exatos ainda emitem; 3 s e 1 ms não emitem.
void testaObsolescencia() {
    const Controlador::Instante instante = Aquisicao::converterTimestamp(TIMESTAMP);
    const Aquisicao a = LeitorAquisicao::converter(aquisicao("s1", 1, 50.0));
    verificar(!Controlador::obsoleta(a, instante + std::chrono::seconds(3)), "3 s exatos nao e obsoleta");
    verificar(Controlador::obsoleta(a, instante + std::chrono::milliseconds(3001)), "3,001 s e obsoleta");
    verificar(!Controlador::obsoleta(a, instante - std::chrono::seconds(10)), "timestamp no futuro conta como novo");

    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 15.0));
    Controlador controlador(dir.caminho());
    verificar(controlador.processarCiclo(instante + std::chrono::milliseconds(3001)) == ResultadoCiclo::Obsoleta,
              "aquisicao velha deve ser Obsoleta");
    verificar(!fs::exists(controlador.caminhoComando()), "aquisicao obsoleta nao pode gerar comando");
    verificar(ArquivoJson::ler(controlador.caminhoTelemetria()).at("ciclo") == 1,
              "aquisicao obsoleta continua publicando telemetria");
    verificar(controlador.idadeUltimaAquisicao() == std::chrono::milliseconds(3001), "idade deve ser informada");
    verificar(controlador.processarCiclo(instante) == ResultadoCiclo::Repetido,
              "o ciclo obsoleto fica registrado e nao e reavaliado");
}

// Sessão nova: ids recomeçam e o comando vai para a sessão nova.
void testaSessaoNovaRecomecaIds() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0, 0));
    Controlador(dir.caminho()).processarCiclo(AGORA);
    dir.publicarPlanta(aquisicao("s1", 2, 50.0, 1));
    Controlador(dir.caminho()).processarCiclo(AGORA);

    dir.publicarPlanta(aquisicao("s2", 1, 50.0, 0));
    Controlador(dir.caminho()).processarCiclo(AGORA);
    verificar(dir.comando().at("sessao") == "s2" && dir.comando().at("id") == 1,
              "sessao nova deve recomecar no id 1");
}

// A memória do liga-desliga sobrevive entre execuções, mas só para a mesma política.
void testaMemoriaDaPoliticaEntreExecucoes() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0, 0, 40.0));
    Controlador(dir.caminho()).processarCiclo(AGORA);  // nível baixo: bomba 100
    dir.publicarPlanta(aquisicao("s1", 2, 58.0, 1, 40.0));
    Controlador(dir.caminho()).processarCiclo(AGORA);
    verificar(dir.comando().at("atuadores").at("bomba") == 100.0,
              "liga-desliga deve lembrar que a bomba estava ligada (58 % dentro da faixa)");

    dir.publicarPlanta(aquisicao("s1", 3, 58.0, 2, 40.0));
    Controlador proporcional(dir.caminho(), std::make_unique<PoliticaProporcional>());
    proporcional.processarCiclo(AGORA);
    verificar(std::fabs(dir.comando().at("atuadores").at("bomba").get<double>() - 160.0 / 3.0) < 1e-9,
              "proporcional deve pedir 53,3 % com o nivel em 58 %");

    dir.publicarPlanta(aquisicao("s1", 4, 58.0, 3, 40.0));
    Controlador(dir.caminho()).processarCiclo(AGORA);
    verificar(dir.comando().at("atuadores").at("bomba") == 0.0,
              "memoria de outra politica nao vale: liga-desliga recomeca desligado");
}

// Alarmes calculados pelo controlador chegam à telemetria.
void testaAlarmesNaTelemetria() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 15.0, 0, 52.0));
    Controlador controlador(dir.caminho());
    controlador.processarCiclo(AGORA);
    const json alarmes = ArquivoJson::ler(controlador.caminhoTelemetria()).at("alarmes");
    verificar(alarmes.size() == 2 && alarmes.at(0).at("codigo") == "NIVEL_BAIXO" &&
                  alarmes.at(1).at("codigo") == "TEMP_ALTA",
              "telemetria deve publicar NIVEL_BAIXO e TEMP_ALTA");
    verificar(controlador.alarmesPublicados().size() == 2, "controlador deve informar os alarmes publicados");
}

// Falha: estado inválido não derruba o controlador; o id parte do ultimo_comando da planta.
void testaEstadoInvalidoRecomeca() {
    DiretorioDados dir;
    std::ofstream(dir.caminho() / "controlador_estado.json") << "{ quebrado";
    dir.publicarPlanta(aquisicao("s1", 5, 50.0, 4));
    Controlador controlador(dir.caminho());
    verificar(controlador.processarCiclo(AGORA) == ResultadoCiclo::Processado, "estado invalido nao impede o ciclo");
    verificar(controlador.avisoEstado().has_value(), "estado invalido deve gerar aviso");
    verificar(dir.comando().at("id") == 5, "sem estado valido, o id parte do ultimo_comando + 1");
    verificar(ArquivoJson::ler(controlador.caminhoEstado()).at("ciclo") == 5, "o estado deve ser regravado valido");
}

// Confirmação visível na telemetria: comando_solicitado traz o id pedido, e ultimo_comando
// mostra o que a planta aceitou. Com dado obsoleto, a telemetria mostra o comando anterior confirmado.
void testaTelemetriaMostraComandoEConfirmacao() {
    DiretorioDados dir;
    const fs::path telemetria = dir.caminho() / "telemetria.json";
    dir.publicarPlanta(aquisicao("s1", 1, 50.0, 0));
    Controlador(dir.caminho()).processarCiclo(AGORA);
    json t = ArquivoJson::ler(telemetria);
    verificar(t.at("comando_solicitado").at("id") == 1 && t.at("comando_solicitado").at("situacao") == "pendente",
              "ciclo 1: comando 1 solicitado e pendente");
    verificar(t.at("comando_solicitado").at("atuadores") == dir.comando().at("atuadores"),
              "comando_solicitado deve ter a mesma atuacao do comando_planta.json");

    dir.publicarPlanta(aquisicao("s1", 2, 52.0, 1));
    Controlador(dir.caminho()).processarCiclo(AGORA);
    t = ArquivoJson::ler(telemetria);
    verificar(t.at("ultimo_comando") == 1 && t.at("comando_solicitado").at("id") == 2,
              "ciclo 2: planta confirmou o 1 e o controlador pediu o 2");

    dir.publicarPlanta(aquisicao("s1", 3, 54.0, 2));
    Controlador(dir.caminho()).processarCiclo(AGORA + std::chrono::seconds(10));  // obsoleta: sem comando novo
    t = ArquivoJson::ler(telemetria);
    verificar(t.at("comando_solicitado").at("id") == 2 && t.at("comando_solicitado").at("situacao") == "confirmado",
              "sem comando novo, a telemetria mostra o 2 confirmado");
}

// Expiração: o controlador parou, a planta zerou os atuadores por falta de comando novo.
// Ao voltar, o controlador marca o comando como expirado e emite o próximo id.
void testaExpiracaoAposPausaDoControlador() {
    DiretorioDados dir;
    dir.publicarPlanta(aquisicao("s1", 1, 50.0, 0));
    Controlador(dir.caminho()).processarCiclo(AGORA);
    dir.publicarPlanta(aquisicao("s1", 2, 50.0, 1));
    Controlador(dir.caminho()).processarCiclo(AGORA);  // confirma o 1, emite o 2

    // A planta aceitou o 2 e depois o deixou expirar (ciclo 8, motivo comando_expirado).
    dir.publicarPlanta(aquisicao("s1", 8, 45.0, 2, 25.0, "comando_expirado"));
    Controlador velho(dir.caminho());
    verificar(velho.processarCiclo(AGORA + std::chrono::seconds(10)) == ResultadoCiclo::Obsoleta, "dado velho");
    verificar(velho.ultimoComando()->situacao() == SituacaoComando::Expirado, "o comando 2 deve estar expirado");
    verificar(ArquivoJson::ler(dir.caminho() / "telemetria.json").at("comando_solicitado").at("situacao") == "expirado",
              "a telemetria deve mostrar a expiracao");

    dir.publicarPlanta(aquisicao("s1", 9, 44.0, 2, 25.0, "comando_expirado"));
    Controlador(dir.caminho()).processarCiclo(AGORA);
    verificar(dir.comando().at("id") == 3, "ao voltar com dado novo, o controlador retoma com o id 3");
}

// Falha: o controlador não aceita política nula.
void testaPoliticaNulaRecusada() {
    try {
        Controlador controlador(fs::temp_directory_path(), nullptr);
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("politica nula deveria ser recusada");
}

}  // namespace

int main() {
    try {
        testaAquisicaoValidaPublicaTelemetria();
        testaRepeticaoECicloNovo();
        testaEntradaInvalidaPreservaTelemetria();
        testaRecuperacaoAposArquivoInvalido();
        testaCicloEmiteComando();
        testaOutraExecucaoNaoRenovaComando();
        testaConfirmacaoEProximoId();
        testaObsolescencia();
        testaSessaoNovaRecomecaIds();
        testaMemoriaDaPoliticaEntreExecucoes();
        testaAlarmesNaTelemetria();
        testaEstadoInvalidoRecomeca();
        testaTelemetriaMostraComandoEConfirmacao();
        testaExpiracaoAposPausaDoControlador();
        testaPoliticaNulaRecusada();
        std::cout << "OK: Controlador - telemetria, repeticao, entrada invalida, recuperacao, comando, outra "
                     "execucao, confirmacao e id, obsolescencia, sessao nova, memoria da politica, alarmes, "
                     "estado invalido, confirmacao na telemetria, expiracao apos pausa e politica nula\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: Controlador - " << erro.what() << '\n';
        return 1;
    }
}
