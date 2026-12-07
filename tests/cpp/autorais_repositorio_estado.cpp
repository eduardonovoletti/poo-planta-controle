// Testes autorais do RepositorioEstado (Repository, etapa 02).

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#include "arquivo_json.hpp"
#include "repositorio_estado.hpp"

namespace fs = std::filesystem;

namespace {

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

class PastaTemporaria {
public:
    PastaTemporaria() {
        const auto marca = std::chrono::steady_clock::now().time_since_epoch().count();
        caminho_ = fs::temp_directory_path() / ("autorais_repositorio_" + std::to_string(marca));
        fs::create_directories(caminho_);
    }
    ~PastaTemporaria() {
        std::error_code ignorado;
        fs::remove_all(caminho_, ignorado);
    }
    fs::path arquivo() const { return caminho_ / "controlador_estado.json"; }
    void escrever(const std::string& texto) const { std::ofstream(arquivo(), std::ios::binary) << texto; }

private:
    fs::path caminho_;
};

bool vazio(const EstadoControlador& e) {
    return !e.sessao && !e.ciclo && !e.comando && !e.politica && !e.memoriaPolitica;
}

// Caso comum: o que foi salvo volta igual na próxima carga (outra instância, como outro processo).
void testaSalvarECarregar() {
    PastaTemporaria pasta;
    EstadoControlador estado;
    estado.sessao = "s1";
    estado.ciclo = 12;
    estado.comando = ComandoAtuacao("s1", 7, 11, Atuacao(100.0, 53.25), SituacaoComando::Confirmado);
    estado.politica = "liga-desliga";
    estado.memoriaPolitica = Atuacao(100.0, 0.0);
    RepositorioEstado(pasta.arquivo()).salvar(estado);

    RepositorioEstado outro(pasta.arquivo());
    const EstadoControlador lido = outro.carregar();
    verificar(!outro.aviso().has_value(), "estado valido nao deve gerar aviso");
    verificar(lido.sessao == std::optional<std::string>("s1") && lido.ciclo == std::optional<long long>(12),
              "sessao e ciclo devem voltar iguais");
    verificar(lido.comando && lido.comando->sessao() == "s1" && lido.comando->id() == 7 && lido.comando->cicloEmissao() == 11 &&
                  lido.comando->atuacao().aquecedor() == 53.25 && lido.comando->confirmado(),
              "comando deve voltar igual");
    verificar(lido.politica == std::optional<std::string>("liga-desliga") && lido.memoriaPolitica &&
                  lido.memoriaPolitica->bomba() == 100.0,
              "politica e memoria devem voltar iguais");
}

// Fronteira: sem arquivo, estado inicial sem aviso; estado inicial salvo também volta vazio.
void testaEstadoInicial() {
    PastaTemporaria pasta;
    RepositorioEstado repositorio(pasta.arquivo());
    verificar(vazio(repositorio.carregar()) && !repositorio.aviso(), "sem arquivo: estado inicial sem aviso");

    repositorio.salvar(EstadoControlador{});
    verificar(vazio(repositorio.carregar()) && !repositorio.aviso(), "estado inicial salvo deve voltar vazio");

    EstadoControlador soPolitica;
    soPolitica.politica = "proporcional";  // política sem memória
    repositorio.salvar(soPolitica);
    const EstadoControlador lido = repositorio.carregar();
    verificar(lido.politica == std::optional<std::string>("proporcional") && !lido.memoriaPolitica,
              "politica sem memoria deve voltar com memoria nula");
}

// Falha: qualquer arquivo inválido volta ao estado inicial com aviso, sem lançar exceção.
void testaArquivoInvalidoVoltaAoInicial() {
    const std::string valido_comando =
        R"({"sessao":"s1","id":7,"ciclo_emissao":3,"atuadores":{"bomba":1.0,"aquecedor":2.0},"situacao":"pendente"})";
    const std::string casos[] = {
        "",
        "{",
        "null",
        "[]",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":null})",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":null,"politica":null,"extra":1})",
        R"({"versao":2,"sessao":"s1","ciclo":3,"comando":null,"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":"3","comando":null,"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":3.0,"comando":null,"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":0,"comando":null,"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":null,"comando":null,"politica":null})",
        R"({"versao":1,"sessao":"","ciclo":3,"comando":null,"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":{"sessao":"s1","id":0,"ciclo_emissao":3,"atuadores":{"bomba":1.0,"aquecedor":2.0},"situacao":"pendente"},"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":{"sessao":"s1","id":7,"ciclo_emissao":3,"atuadores":{"bomba":150.0,"aquecedor":2.0},"situacao":"pendente"},"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":{"sessao":"s1","id":7,"ciclo_emissao":3,"atuadores":{"bomba":1.0,"aquecedor":2.0},"situacao":"aceito"},"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":{"sessao":"s1","id":7,"ciclo_emissao":3,"atuadores":{"bomba":true,"aquecedor":2.0},"situacao":"pendente"},"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":{"sessao":"s1","id":7,"atuadores":{"bomba":1.0,"aquecedor":2.0},"situacao":"pendente"},"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":{"sessao":"s1","id":7,"ciclo_emissao":0,"atuadores":{"bomba":1.0,"aquecedor":2.0},"situacao":"pendente"},"politica":null})",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":)" + valido_comando + R"(,"politica":{"nome":"liga-desliga"}})",
        R"({"versao":1,"sessao":"s1","ciclo":3,"comando":)" + valido_comando + R"(,"politica":{"nome":7,"memoria":null}})",
    };
    PastaTemporaria pasta;
    for (const std::string& texto : casos) {
        pasta.escrever(texto);
        RepositorioEstado repositorio(pasta.arquivo());
        const EstadoControlador estado = repositorio.carregar();
        verificar(vazio(estado), "arquivo invalido deve voltar ao estado inicial: " + texto);
        verificar(repositorio.aviso().has_value(), "arquivo invalido deve gerar aviso: " + texto);
    }

    // Depois de um arquivo inválido, salvar volta a funcionar normalmente.
    RepositorioEstado repositorio(pasta.arquivo());
    EstadoControlador estado;
    estado.sessao = "s2";
    estado.ciclo = 1;
    repositorio.salvar(estado);
    verificar(repositorio.carregar().sessao == std::optional<std::string>("s2") && !repositorio.aviso(),
              "salvar deve substituir o arquivo invalido");
}

// Falha: destino impossível ao salvar lança ErroArquivoJson.
void testaSalvarEmDestinoImpossivel() {
    PastaTemporaria pasta;
    fs::create_directories(pasta.arquivo());  // o destino é uma pasta
    try {
        RepositorioEstado(pasta.arquivo()).salvar(EstadoControlador{});
    } catch (const ErroArquivoJson&) {
        return;
    }
    throw std::runtime_error("salvar sobre uma pasta deveria lancar ErroArquivoJson");
}

}  // namespace

int main() {
    try {
        testaSalvarECarregar();
        testaEstadoInicial();
        testaArquivoInvalidoVoltaAoInicial();
        testaSalvarEmDestinoImpossivel();
        std::cout << "OK: RepositorioEstado - salvar e carregar, estado inicial, arquivo invalido volta ao "
                     "inicial com aviso e destino impossivel\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: RepositorioEstado - " << erro.what() << '\n';
        return 1;
    }
}
