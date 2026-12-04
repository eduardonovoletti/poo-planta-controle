#pragma once

#include <string>

// Uma leitura validada de uma grandeza da planta (por exemplo, LT-01 = 48.5 %).
//
// Invariante: todo objeto Medicao existente tem tag não vazia, tipo conhecido,
// unidade compatível com o tipo, status "operando" e valor finito em [0, 100].
// O construtor é o único lugar que define os atributos e lança
// std::invalid_argument se a leitura violar a invariante; por isso um objeto
// inválido nunca chega a existir.
//
// A classe é imutável: não há setters. Cada aquisição nova cria medições novas,
// porque uma medição registra um fato de um ciclo específico.
class Medicao {
public:
    static constexpr double VALOR_MINIMO = 0.0;
    static constexpr double VALOR_MAXIMO = 100.0;

    Medicao(std::string tag, std::string tipo, double valor,
            std::string unidade, std::string status);

    const std::string& tag() const { return tag_; }
    const std::string& tipo() const { return tipo_; }
    double valor() const { return valor_; }
    const std::string& unidade() const { return unidade_; }
    const std::string& status() const { return status_; }

    // Unidade exigida para cada tipo conhecido: "nivel" -> "%", "temperatura" -> "C".
    // Lança std::invalid_argument para tipo desconhecido.
    static std::string unidadeEsperada(const std::string& tipo);

private:
    std::string tag_;
    std::string tipo_;
    double valor_;
    std::string unidade_;
    std::string status_;
};
