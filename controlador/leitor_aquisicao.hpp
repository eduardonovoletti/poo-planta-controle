#pragma once

#include <filesystem>
#include <stdexcept>

#include "aquisicao.hpp"
#include "vendor/nlohmann/json.hpp"

// Único tipo de erro que o restante do controlador precisa tratar ao adquirir:
// arquivo ausente, JSON quebrado, campo faltando, tipo errado ou valor inválido.
class ErroAquisicao : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Transforma o planta.json em uma Aquisicao validada.
//
// Regras de forma (as regras de valor ficam em Medicao, Atuacao e Aquisicao):
// - a raiz é um objeto com exatamente os 9 campos do contrato;
// - cada leitura tem exatamente tag, tipo, valor, unidade e status;
// - atuadores tem exatamente bomba e aquecedor;
// - inteiros são inteiros JSON (sem texto, sem booleano, sem número com casas decimais);
// - números são números JSON (sem texto e sem booleano);
// - campos extras são recusados (decisão da equipe: o arquivo deve seguir o contrato à risca).
class LeitorAquisicao {
public:
    // Lê o arquivo e converte. Lança ErroAquisicao em qualquer falha.
    static Aquisicao ler(const std::filesystem::path& caminho);

    // Converte um documento já interpretado. Separado de ler() para ser
    // testado sem criar arquivos. Lança ErroAquisicao em qualquer falha.
    static Aquisicao converter(const nlohmann::json& documento);
};
