#pragma once

#include "politica_controle.hpp"

// Faixa de operação de uma grandeza: abaixo do mínimo liga, acima do máximo desliga.
// Invariante (verificada por quem a usa): finitos, em [0, 100] e minimo < maximo.
struct Faixa {
    double minimo;
    double maximo;
};

// Liga-desliga com histerese (CENARIO.md, seção 5), para cada atuador:
// - medição abaixo do mínimo da faixa  -> 100 %;
// - medição acima do máximo da faixa   -> 0 %;
// - medição dentro da faixa (inclusive nas bordas) -> mantém a última decisão.
//
// A última decisão é o estado da política; é ela que evita ligar e desligar a cada
// oscilação do ruído. Sem memória (início ou sessão nova), parte de tudo desligado.
class PoliticaLigaDesliga : public PoliticaControle {
public:
    // Faixas do cenário: nível 55 a 65 %, temperatura 38 a 42 C.
    PoliticaLigaDesliga();

    // Lança std::invalid_argument se uma faixa for inválida.
    PoliticaLigaDesliga(Faixa nivel, Faixa temperatura);

    Atuacao decidir(const Aquisicao& aquisicao) override;
    std::string nome() const override { return "liga-desliga"; }
    std::optional<Atuacao> memoria() const override { return ultimaDecisao_; }
    void restaurar(const std::optional<Atuacao>& memoria) override;

    const Atuacao& ultimaDecisao() const { return ultimaDecisao_; }

    // Regra de um atuador, isolada para teste.
    static double decidirAtuador(double medicao, Faixa faixa, double anterior);

private:
    Faixa nivel_;
    Faixa temperatura_;
    Atuacao ultimaDecisao_;
};
