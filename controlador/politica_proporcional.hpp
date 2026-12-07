#pragma once

#include "politica_controle.hpp"

// Parâmetros da regra proporcional de um atuador:
// atuação = base + kp * (alvo - medição), limitada a [0, 100].
struct ParametrosProporcional {
    double alvo;
    double base;  // atuação de equilíbrio: a que mantém a grandeza parada no alvo
    double kp;    // % de atuação por unidade de erro
};

// Proporcional (CENARIO.md, seção 5). Não guarda estado: a mesma leitura sempre
// gera a mesma decisão, por isso memoria() é nullopt e restaurar() não faz nada.
class PoliticaProporcional : public PoliticaControle {
public:
    // Parâmetros do cenário:
    // nível: alvo 60 %, base 100/3 % (bomba repõe o consumo), kp 10;
    // temperatura: alvo 40 C, base 160/3 % (aquecedor repõe a perda a 40 C), kp 10.
    PoliticaProporcional();

    // Lança std::invalid_argument para parâmetro não finito, alvo ou base fora de [0, 100]
    // ou kp negativo.
    PoliticaProporcional(ParametrosProporcional nivel, ParametrosProporcional temperatura);

    Atuacao decidir(const Aquisicao& aquisicao) override;
    std::string nome() const override { return "proporcional"; }
    std::optional<Atuacao> memoria() const override { return std::nullopt; }
    void restaurar(const std::optional<Atuacao>&) override {}

    // Regra de um atuador, isolada para teste.
    static double calcular(double medicao, const ParametrosProporcional& parametros);

private:
    ParametrosProporcional nivel_;
    ParametrosProporcional temperatura_;
};
