#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "aquisicao.hpp"
#include "atuacao.hpp"

// Strategy: a regra que transforma uma aquisição validada na atuação desejada.
//
// O Controlador conhece só esta interface; trocar a política não muda o Controlador.
// Cada política concreta guarda seus próprios parâmetros (CENARIO.md, seção 5).
class PoliticaControle {
public:
    virtual ~PoliticaControle() = default;

    // Decide bomba e aquecedor para esta aquisição. Sempre devolve valores em [0, 100].
    virtual Atuacao decidir(const Aquisicao& aquisicao) = 0;

    // Nome usado em --politica e guardado no estado do controlador.
    virtual std::string nome() const = 0;

    // Memória que precisa sobreviver entre execuções --uma-vez.
    // nullopt para políticas sem estado (a mesma leitura sempre gera a mesma decisão).
    virtual std::optional<Atuacao> memoria() const = 0;

    // Recoloca a memória salva; nullopt volta ao estado inicial da política.
    virtual void restaurar(const std::optional<Atuacao>& memoria) = 0;

    // Fábrica a partir do nome: "liga-desliga" ou "proporcional", com os parâmetros do cenário.
    // Lança std::invalid_argument para nome desconhecido.
    static std::unique_ptr<PoliticaControle> criar(const std::string& nome);

    static const std::vector<std::string>& nomesValidos();

protected:
    PoliticaControle() = default;
    PoliticaControle(const PoliticaControle&) = default;
    PoliticaControle& operator=(const PoliticaControle&) = default;
};
