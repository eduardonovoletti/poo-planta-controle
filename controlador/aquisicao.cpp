#include "aquisicao.hpp"

#include <cctype>
#include <ctime>
#include <stdexcept>
#include <utility>

namespace {

// Motivos de estado seguro que a planta publica. "sem_comando" não aparece
// na lista do CONTRATO.md, mas é o valor inicial usado por planta/simulador.py.
bool motivoConhecido(const std::string& motivo) {
    return motivo == "sem_arquivo" || motivo == "comando_invalido" ||
           motivo == "comando_expirado" || motivo == "sem_comando";
}

int lerInteiro(const std::string& texto, std::size_t inicio, std::size_t tamanho) {
    int valor = 0;
    for (std::size_t i = inicio; i < inicio + tamanho; ++i) {
        valor = valor * 10 + (texto[i] - '0');
    }
    return valor;
}

}  // namespace

Aquisicao::Instante Aquisicao::converterTimestamp(const std::string& timestamp) {
    // Molde: AAAA-MM-DDTHH:MM:SSZ  (d = dígito; os demais caracteres são fixos)
    static const std::string molde = "dddd-dd-ddTdd:dd:ddZ";
    bool formatoOk = timestamp.size() == molde.size();
    for (std::size_t i = 0; formatoOk && i < molde.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(timestamp[i]);
        formatoOk = molde[i] == 'd' ? std::isdigit(c) != 0 : timestamp[i] == molde[i];
    }
    if (!formatoOk) {
        throw std::invalid_argument("timestamp fora do formato AAAA-MM-DDTHH:MM:SSZ: '" +
                                    timestamp + "'");
    }

    std::tm campos{};
    campos.tm_year = lerInteiro(timestamp, 0, 4) - 1900;
    campos.tm_mon = lerInteiro(timestamp, 5, 2) - 1;
    campos.tm_mday = lerInteiro(timestamp, 8, 2);
    campos.tm_hour = lerInteiro(timestamp, 11, 2);
    campos.tm_min = lerInteiro(timestamp, 14, 2);
    campos.tm_sec = lerInteiro(timestamp, 17, 2);
    const std::tm digitado = campos;

    // timegm normaliza datas inexistentes (30/02 vira 02/03). Se a conversão de
    // volta não reproduzir o que foi digitado, a data/hora não existe.
    const std::time_t segundos = timegm(&campos);
    std::tm conferido{};
    gmtime_r(&segundos, &conferido);
    if (conferido.tm_year != digitado.tm_year || conferido.tm_mon != digitado.tm_mon ||
        conferido.tm_mday != digitado.tm_mday || conferido.tm_hour != digitado.tm_hour ||
        conferido.tm_min != digitado.tm_min || conferido.tm_sec != digitado.tm_sec) {
        throw std::invalid_argument("timestamp com data ou hora inexistente: '" + timestamp + "'");
    }
    return std::chrono::system_clock::from_time_t(segundos);
}

Aquisicao::Aquisicao(int versao, std::string sessao, long long ciclo, std::string timestamp,
                     std::vector<Medicao> medicoes, Atuacao atuadores, long long ultimoComando,
                     std::optional<std::string> erroComando,
                     std::optional<std::string> motivoSeguro)
    : versao_(versao),
      sessao_(std::move(sessao)),
      ciclo_(ciclo),
      timestamp_(std::move(timestamp)),
      instante_(converterTimestamp(timestamp_)),
      medicoes_(std::move(medicoes)),
      atuadores_(atuadores),
      ultimoComando_(ultimoComando),
      erroComando_(std::move(erroComando)),
      motivoSeguro_(std::move(motivoSeguro)) {
    if (versao_ != 1) {
        throw std::invalid_argument("versao do contrato nao suportada: " + std::to_string(versao_));
    }
    if (sessao_.empty()) {
        throw std::invalid_argument("aquisicao sem sessao");
    }
    if (ciclo_ < 1) {
        throw std::invalid_argument("ciclo deve ser positivo");
    }
    if (ultimoComando_ < 0) {
        throw std::invalid_argument("ultimo_comando nao pode ser negativo");
    }
    if (motivoSeguro_ && !motivoConhecido(*motivoSeguro_)) {
        throw std::invalid_argument("motivo_seguro desconhecido: '" + *motivoSeguro_ + "'");
    }

    int niveis = 0;
    int temperaturas = 0;
    for (const Medicao& m : medicoes_) {
        if (m.tipo() == "nivel") {
            ++niveis;
        } else if (m.tipo() == "temperatura") {
            ++temperaturas;
        }
    }
    if (niveis != 1 || temperaturas != 1) {
        throw std::invalid_argument(
            "aquisicao precisa de exatamente uma leitura de nivel e uma de temperatura");
    }
}

bool Aquisicao::mesmaIdentidade(const std::string& sessao, long long ciclo) const {
    return sessao_ == sessao && ciclo_ == ciclo;
}

const Medicao& Aquisicao::medicao(const std::string& tipo) const {
    for (const Medicao& m : medicoes_) {
        if (m.tipo() == tipo) {
            return m;
        }
    }
    throw std::out_of_range("aquisicao sem medicao do tipo '" + tipo + "'");
}
