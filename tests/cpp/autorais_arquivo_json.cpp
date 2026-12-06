// Testes autorais de ArquivoJson (leitura e gravação atômica).

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

#include "arquivo_json.hpp"

using nlohmann::json;
namespace fs = std::filesystem;

namespace {

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

void verificarRecusa(const std::function<void()>& acao, const std::string& caso) {
    try {
        acao();
    } catch (const ErroArquivoJson&) {
        return;
    }
    throw std::runtime_error("deveria lancar ErroArquivoJson: " + caso);
}

class DiretorioTemporario {
public:
    DiretorioTemporario() {
        const auto marca = std::chrono::steady_clock::now().time_since_epoch().count();
        caminho_ = fs::temp_directory_path() / ("autorais_arquivo_json_" + std::to_string(marca));
        fs::create_directories(caminho_);
    }
    ~DiretorioTemporario() {
        std::error_code ignorado;
        fs::remove_all(caminho_, ignorado);
    }
    const fs::path& caminho() const { return caminho_; }

    // Quantos arquivos existem na pasta (para detectar temporários esquecidos).
    int quantidadeDeArquivos() const {
        int total = 0;
        for ([[maybe_unused]] const auto& item : fs::directory_iterator(caminho_)) {
            ++total;
        }
        return total;
    }

private:
    fs::path caminho_;
};

// Caso comum: o que é gravado é lido de volta igual, sem sobrar temporário.
void testaGravarELerDeVolta() {
    DiretorioTemporario dir;
    const fs::path destino = dir.caminho() / "telemetria.json";
    const json documento = {{"ciclo", 3}, {"valor", 47.004}, {"alarmes", json::array()}};
    ArquivoJson::gravarAtomico(destino, documento);
    verificar(ArquivoJson::ler(destino) == documento, "documento lido deve ser igual ao gravado");
    verificar(dir.quantidadeDeArquivos() == 1, "nao pode sobrar arquivo temporario na pasta");
}

// Caso comum: gravar de novo substitui o documento inteiro.
void testaSegundaGravacaoSubstitui() {
    DiretorioTemporario dir;
    const fs::path destino = dir.caminho() / "telemetria.json";
    ArquivoJson::gravarAtomico(destino, {{"ciclo", 3}, {"campo_antigo", true}});
    ArquivoJson::gravarAtomico(destino, {{"ciclo", 4}});
    verificar(ArquivoJson::ler(destino) == json{{"ciclo", 4}},
              "segunda gravacao deve substituir o documento inteiro");
    verificar(dir.quantidadeDeArquivos() == 1, "nao pode sobrar arquivo temporario apos substituir");
}

// Falha: documento que não pode ser serializado não estraga o anterior.
void testaFalhaPreservaDocumentoAnterior() {
    DiretorioTemporario dir;
    const fs::path destino = dir.caminho() / "telemetria.json";
    const json anterior = {{"anterior", true}};
    ArquivoJson::gravarAtomico(destino, anterior);

    const json invalido = {{"texto", std::string("\xff\xfe")}};  // não é UTF-8 válido
    verificarRecusa([&] { ArquivoJson::gravarAtomico(destino, invalido); }, "texto nao UTF-8");
    verificar(ArquivoJson::ler(destino) == anterior, "falha deve preservar o documento anterior");
    verificar(dir.quantidadeDeArquivos() == 1, "falha nao pode deixar temporario");
}

// Falha: pasta de destino inexistente e destino que é uma pasta.
void testaDestinoImpossivel() {
    DiretorioTemporario dir;
    verificarRecusa([&] {
        ArquivoJson::gravarAtomico(dir.caminho() / "nao_existe" / "telemetria.json", {{"a", 1}});
    }, "pasta inexistente");

    const fs::path pasta = dir.caminho() / "telemetria.json";
    fs::create_directories(pasta / "conteudo");
    verificarRecusa([&] { ArquivoJson::gravarAtomico(pasta, {{"a", 1}}); }, "destino e uma pasta");
    verificar(fs::is_directory(pasta / "conteudo"), "falha nao pode apagar o destino existente");
    verificar(dir.quantidadeDeArquivos() == 1, "falha ao renomear nao pode deixar temporario");
}

// Falha: leitura de arquivo ausente e de JSON quebrado.
void testaLeituraInvalida() {
    DiretorioTemporario dir;
    verificarRecusa([&] { ArquivoJson::ler(dir.caminho() / "ausente.json"); }, "arquivo ausente");
    const fs::path quebrado = dir.caminho() / "quebrado.json";
    std::ofstream(quebrado) << "{\"ciclo\": ";
    verificarRecusa([&] { ArquivoJson::ler(quebrado); }, "JSON cortado");
}

}  // namespace

int main() {
    try {
        testaGravarELerDeVolta();
        testaSegundaGravacaoSubstitui();
        testaFalhaPreservaDocumentoAnterior();
        testaDestinoImpossivel();
        testaLeituraInvalida();
        std::cout << "OK: ArquivoJson - grava e le de volta, substitui, preserva o anterior na falha, "
                     "destino impossivel e leitura invalida\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: ArquivoJson - " << erro.what() << '\n';
        return 1;
    }
}
