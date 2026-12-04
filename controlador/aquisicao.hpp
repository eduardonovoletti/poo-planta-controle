#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include "atuacao.hpp"
#include "medicao.hpp"

// Um snapshot validado de planta.json.
//
// Identidade: o par (sessao, ciclo). O timestamp NÃO identifica a aquisição,
// porque vários ciclos podem cair no mesmo segundo; ele serve para medir a idade.
//
// Invariante (verificada no construtor, que lança std::invalid_argument):
// - versao == 1, sessao não vazia, ciclo >= 1, ultimo_comando >= 0;
// - timestamp no formato AAAA-MM-DDTHH:MM:SSZ e com data/hora existentes;
// - exatamente uma medição de nível e uma de temperatura;
// - motivo_seguro ausente ou um dos motivos conhecidos.
// As regras de cada medição isolada ficam na própria Medicao; aqui ficam
// as regras do conjunto. A classe não conhece JSON: quem lê o arquivo é o
// LeitorAquisicao, que entrega valores já separados.
class Aquisicao {
public:
    using Instante = std::chrono::system_clock::time_point;

    Aquisicao(int versao, std::string sessao, long long ciclo, std::string timestamp,
              std::vector<Medicao> medicoes, Atuacao atuadores, long long ultimoComando,
              std::optional<std::string> erroComando, std::optional<std::string> motivoSeguro);

    int versao() const { return versao_; }
    const std::string& sessao() const { return sessao_; }
    long long ciclo() const { return ciclo_; }
    const std::string& timestamp() const { return timestamp_; }
    Instante instante() const { return instante_; }
    const std::vector<Medicao>& medicoes() const { return medicoes_; }
    const Atuacao& atuadores() const { return atuadores_; }
    long long ultimoComando() const { return ultimoComando_; }
    const std::optional<std::string>& erroComando() const { return erroComando_; }
    const std::optional<std::string>& motivoSeguro() const { return motivoSeguro_; }

    // true somente se sessão E ciclo forem iguais.
    bool mesmaIdentidade(const std::string& sessao, long long ciclo) const;

    // Medição do tipo pedido ("nivel" ou "temperatura").
    // Lança std::out_of_range se o tipo não existir na aquisição.
    const Medicao& medicao(const std::string& tipo) const;

    // Converte "AAAA-MM-DDTHH:MM:SSZ" (UTC) em instante.
    // Lança std::invalid_argument para formato ou data inválidos.
    static Instante converterTimestamp(const std::string& timestamp);

private:
    int versao_;
    std::string sessao_;
    long long ciclo_;
    std::string timestamp_;
    Instante instante_;
    std::vector<Medicao> medicoes_;
    Atuacao atuadores_;
    long long ultimoComando_;
    std::optional<std::string> erroComando_;
    std::optional<std::string> motivoSeguro_;
};
