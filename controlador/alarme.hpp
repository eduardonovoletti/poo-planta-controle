#pragma once

#include <optional>
#include <string>

#include "aquisicao.hpp"

// Um alarme ativo, como aparece na lista "alarmes" da telemetria.
//
// Invariante: código e mensagem não vazios; severidade "aviso" ou "critico".
// O construtor lança std::invalid_argument se a invariante for violada.
// A classe é imutável.
class Alarme {
public:
    Alarme(std::string codigo, std::string mensagem, std::string severidade);

    const std::string& codigo() const { return codigo_; }
    const std::string& mensagem() const { return mensagem_; }
    const std::string& severidade() const { return severidade_; }

private:
    std::string codigo_;
    std::string mensagem_;
    std::string severidade_;
};

// Sentido em que o limite é violado. Os limites são INCLUSIVOS (CENARIO.md, seção 6):
// o valor exatamente no limite já ativa o alarme.
enum class Direcao {
    MenorOuIgual,  // alarme quando valor <= limite (ex.: NIVEL_BAIXO)
    MaiorOuIgual   // alarme quando valor >= limite (ex.: NIVEL_ALTO, TEMP_ALTA)
};

// Uma regra de alarme sobre uma grandeza da aquisição.
//
// Cada alarme do cenário é um objeto desta classe com dados diferentes, e não
// uma subclasse: as regras diferem só nos parâmetros, não no comportamento.
class RegraLimite {
public:
    // grandeza: "nivel" ou "temperatura". Lança std::invalid_argument para grandeza
    // desconhecida, limite não finito ou dados de alarme inválidos.
    RegraLimite(std::string codigo, std::string grandeza, Direcao direcao, double limite,
                std::string severidade, std::string mensagem);

    const std::string& codigo() const { return codigo_; }
    const std::string& grandeza() const { return grandeza_; }
    Direcao direcao() const { return direcao_; }
    double limite() const { return limite_; }

    // true se o valor atinge ou ultrapassa o limite no sentido da regra.
    bool violada(double valor) const;

    // Alarme ativo se a medição da grandeza violar a regra; nullopt caso contrário.
    std::optional<Alarme> avaliar(const Aquisicao& aquisicao) const;

private:
    std::string codigo_;
    std::string grandeza_;
    Direcao direcao_;
    double limite_;
    std::string severidade_;
    std::string mensagem_;
};
