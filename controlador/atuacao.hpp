#pragma once

// Percentuais dos dois atuadores da planta: bomba e aquecedor.
//
// Invariante: os dois valores são finitos e ficam em [0, 100].
// O construtor lança std::invalid_argument se a invariante for violada.
// É usada para os atuadores observados na aquisição e, na etapa 02,
// para a atuação decidida pela política. A classe é imutável.
class Atuacao {
public:
    static constexpr double MINIMO = 0.0;
    static constexpr double MAXIMO = 100.0;

    Atuacao(double bomba, double aquecedor);

    double bomba() const { return bomba_; }
    double aquecedor() const { return aquecedor_; }

private:
    double bomba_;
    double aquecedor_;
};
