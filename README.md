# Planta, controlador e supervisório — projeto da dupla

Projeto final de POO (2026/2). Uma planta simulada (tanque com nível e temperatura),
um **controlador em C++** que decide bomba e aquecedor e um **supervisório em
Python/Streamlit** que mostra a operação e guarda o histórico. Os três rodam em processos
separados e conversam por arquivos JSON locais.

**Fork de entrega:** [eduardonovoletti/poo-planta-controle](https://github.com/eduardonovoletti/poo-planta-controle),
branch `main`. O guia original do professor continua mais abaixo, a partir de "Starter de POO".

| Documento | Conteúdo |
|---|---|
| [docs/CENARIO.md](docs/CENARIO.md) | grandezas, alvos, políticas, alarmes, diagnósticos, prazos e limites da simulação |
| [docs/ARQUITETURA.md](docs/ARQUITETURA.md) | classes, diagramas UML (C++ na seção 3, Python na seção 8.3), fluxo do ciclo, padrões e decisões |
| [docs/CONTRATO.md](docs/CONTRATO.md) | contrato dos arquivos JSON (fornecido pelo professor) |
| [docs/DEMONSTRACAO.md](docs/DEMONSTRACAO.md) | roteiro da demonstração de 10–12 minutos |
| [docs/PROCESSO.md](docs/PROCESSO.md) | como o trabalho foi feito: rotina de cada etapa e linha do tempo |
| [docs/RELATORIO.pdf](docs/RELATORIO.pdf) | relatório final em formato de artigo (ABNT): principais decisões e resultados; o texto-fonte é o [docs/RELATORIO.html](docs/RELATORIO.html) |
| [AI_LOG.md](AI_LOG.md) | registro de uso de IA |

## 1. Cenário

| Grandeza | Tag | Unidade | Alvo | Faixa de operação |
|---|---|---|---|---|
| nível | `LT-01` | `%` | 60 % | 55 a 65 % |
| temperatura | `TT-01` | `C` | 40 °C | 38 a 42 °C |

Atuadores: `bomba` (0–100 %, enche o tanque) e `aquecedor` (0–100 %). O líquido é consumido
e perde calor a cada ciclo. Valores de equilíbrio do modelo: bomba 33,3 % e aquecedor 53,3 %
a 40 °C; a temperatura máxima alcançável é 57,5 °C. As contas estão em
[docs/CENARIO.md](docs/CENARIO.md), seção 3.

**Alarmes** (calculados pelo controlador, limites inclusivos):

| Código | Regra | Severidade |
|---|---|---|
| `NIVEL_BAIXO` | nível ≤ 20 % | crítico |
| `NIVEL_ALTO` | nível ≥ 90 % | crítico |
| `TEMP_ALTA` | temperatura ≥ 50 °C | aviso |

**Diagnósticos de aquisição** (calculados pelo supervisório): `AQUISICAO_INDISPONIVEL`
(telemetria ausente ou inválida) e `AQUISICAO_OBSOLETA` (telemetria com mais de 3 s).

## 2. Dependências

| Parte | O que precisa | Como obter |
|---|---|---|
| controlador C++ | `g++` com C++17 e `make` (testado com g++ 13.3) | `sudo apt install -y build-essential` |
| biblioteca JSON do C++ | nlohmann/json 3.11.3, só cabeçalho | já está no repositório, em `controlador/vendor/nlohmann/` (licença MIT); nada a instalar |
| planta | Python 3 (só biblioteca padrão) | `sudo apt install -y python3 python3-venv` |
| supervisório e cobertura | Streamlit, pandas, coverage, gcovr (`requirements-dev.txt`) | ambiente virtual, abaixo |
| cobertura C++ | `gcov` (vem com o g++) e `gcovr` (pelo `requirements-dev.txt`) | — |

Num ambiente limpo (Ubuntu ou WSL), na raiz do repositório:

```bash
sudo apt install -y build-essential python3 python3-venv
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
make build
```

No WSL, deixe o repositório no disco do Linux (por exemplo `/root/poo-planta-controle`), e não em
`/mnt/c`: lá, importar o Streamlit levou 33 s (1,7 s no disco do Linux), e a primeira abertura
da tela, cerca de 85 s.

## 3. Como executar os três processos

Abra três terminais na raiz do repositório:

```bash
# terminal 1: planta (1 ciclo por segundo; Ctrl+C encerra)
make planta PYTHON=.venv/bin/python

# terminal 2: controlador em modo contínuo
./build/controlador --dados dados                        # política liga-desliga (padrão)
./build/controlador --dados dados --politica proporcional

# terminal 3: supervisório, em http://localhost:8501
make supervisor PYTHON=.venv/bin/python
```

A ordem de início não importa. Enquanto a planta não publicou nada, o controlador avisa
na saída de erro e tenta de novo, e a tela mostra `AQUISICAO_INDISPONIVEL`.

## 4. Parâmetros

**Controlador** (`./build/controlador --ajuda`):

| Opção | Efeito | Padrão |
|---|---|---|
| `--dados DIR` | pasta dos arquivos JSON (obrigatória) | — |
| `--uma-vez` | processa uma aquisição e encerra | modo contínuo |
| `--intervalo-ms N` | pausa entre leituras no modo contínuo (50 a 60000) | 500 |
| `--politica NOME` | `liga-desliga` ou `proporcional` | `liga-desliga` |

Retorno: 0 ok; 1 aquisição ou arquivo inválido; 2 argumentos inválidos.

**Planta** (`python3 -m planta.simulador`): `--dados` (padrão `dados`), `--seed` (7),
`--passos` (0 = até Ctrl+C), `--intervalo` (1 s), `--timeout-comando` (5 ciclos).

**Supervisório:** a variável `POO_DADOS` troca a pasta lida (padrão `dados`). A tela se
atualiza a cada 1 s e pode ser pausada pelo botão no topo. Ela mostra a hora local de
Brasília (UTC−3); o contrato e o histórico continuam em UTC. O tema (escuro com destaque
laranja) fica em `.streamlit/config.toml`.

**Políticas** (valores fixos no código, explicados em [docs/CENARIO.md](docs/CENARIO.md), seção 5):

| Política | Nível | Temperatura |
|---|---|---|
| liga-desliga com histerese | faixa 55–65 % | faixa 38–42 °C |
| proporcional | alvo 60 %, base 33,3 %, Kp 10 | alvo 40 °C, base 53,3 %, Kp 10 |

**Prazos:** dado obsoleto acima de 3 s (o limite exato ainda vale); a planta expira o comando
após 5 ciclos sem comando novo.

## 5. Contratos e comunicação

| Arquivo | Escritor (único) | Leitores |
|---|---|---|
| `dados/planta.json` | planta | controlador |
| `dados/comando_planta.json` | controlador | planta |
| `dados/telemetria.json` | controlador | supervisório |
| `dados/controlador_estado.json` | controlador | controlador (próxima execução) |
| `dados/historico.sqlite3` | supervisório | supervisório |

- **Exceção na demonstração:** o `tools/enviar_comando.py`, comissionador manual fornecido pelo
  professor, também grava o `comando_planta.json`. Ele só é usado no passo 3 do
  [roteiro da demonstração](docs/DEMONSTRACAO.md), com o controlador parado, para levar o nível
  até o alarme. Assim, o arquivo continua com um escritor de cada vez. O comissionador não é um
  comando de operador do projeto e não passa pela tela. Ele usa o id `ultimo_comando + 1`, e o
  controlador, quando volta, emite `max(id salvo, ultimo_comando) + 1`, então a sequência de ids
  continua crescente.
- **Identidade de uma aquisição:** o par sessão + ciclo. O `timestamp` só mede a idade do dado.
- **Gravação atômica:** cada escritor grava o JSON completo num arquivo temporário da mesma
  pasta e o renomeia por cima do destino. Um leitor nunca vê um arquivo pela metade.
- **Confirmação:** cada comando tem um `id` crescente. A planta confirma publicando
  `ultimo_comando` ≥ id. Sem comando novo por 5 ciclos, ela zera os atuadores (estado seguro).
- **Dados antigos:** acima de 3 s, o controlador publica a telemetria mas não emite comando,
  e a tela mostra `AQUISICAO_OBSOLETA`.
- **Recuperação da comunicação:** nenhum processo precisa ser reiniciado. Quando a planta volta,
  a próxima aquisição válida é processada normalmente; numa sessão nova, os ids antigos são
  descartados. Quando o controlador volta, ele relê o estado salvo e continua os ids. A tela
  limpa o diagnóstico sozinha na próxima telemetria válida.
- A telemetria tem o campo extra `comando_solicitado` (id, ciclo de emissão, atuadores pedidos e
  situação), para a tela mostrar a confirmação. Ele está descrito em [docs/ARQUITETURA.md](docs/ARQUITETURA.md), seção 6.1.

## 6. Estratégias e padrões

| Padrão | Onde | Por que |
|---|---|---|
| **Strategy** | `PoliticaControle` (interface), `PoliticaLigaDesliga`, `PoliticaProporcional` | trocar a regra de controle (`--politica`) sem mudar o `Controlador` |
| **Command** | `ComandoAtuacao`, `GerenciadorComandos` | o pedido de atuação vira um objeto com id, situação (pendente, confirmado, expirado) e acompanhamento |
| **Repository** | `RepositorioEstado` (C++), `RepositorioHistorico` (Python) | esconder o formato do arquivo e do SQLite; o resto do código não conhece JSON de estado nem SQL |

**Diagrama de classes (resumo).** Os diagramas completos, com atributos e métodos, estão em
[docs/ARQUITETURA.md](docs/ARQUITETURA.md): seção 3 (C++) e seção 8.3 (Python).

```mermaid
classDiagram
    direction LR
    class Controlador {
        +processarCiclo(agora) ResultadoCiclo
    }
    class PoliticaControle {
        <<interface>>
        +decidir(aquisicao) Atuacao
        +nome() string
        +memoria() optional~Atuacao~
        +restaurar(memoria)
    }
    class PoliticaLigaDesliga
    class PoliticaProporcional
    class GerenciadorComandos {
        +observar(aquisicao)
        +emitir(atuacao) ComandoAtuacao
    }
    class ComandoAtuacao {
        +acompanhar(ultimoComando, ciclo, expirou)
        +paraContrato() json
    }
    class RepositorioEstado {
        +carregar() EstadoControlador
        +salvar(estado)
    }
    class AvaliadorAlarmes {
        +avaliar(aquisicao) vector~Alarme~
    }
    class RegraLimite
    class Alarme
    class LeitorAquisicao {
        +ler(caminho)$ Aquisicao
    }
    class Aquisicao
    class Medicao
    class Atuacao
    class Telemetria {
        +montar(aquisicao, alarmes, comando)$ json
    }
    class ArquivoJson {
        +ler(caminho)$ json
        +gravarAtomico(caminho, json)$
    }

    PoliticaControle <|.. PoliticaLigaDesliga
    PoliticaControle <|.. PoliticaProporcional
    Controlador *-- PoliticaControle : Strategy
    Controlador *-- AvaliadorAlarmes
    Controlador *-- RepositorioEstado : Repository
    Controlador ..> GerenciadorComandos : um por ciclo
    GerenciadorComandos o-- ComandoAtuacao : Command
    AvaliadorAlarmes *-- RegraLimite
    RegraLimite ..> Alarme : cria
    Controlador ..> LeitorAquisicao
    LeitorAquisicao ..> Aquisicao : cria
    Aquisicao *-- Medicao
    Aquisicao *-- Atuacao
    ComandoAtuacao *-- Atuacao
    Controlador ..> Telemetria
    Controlador ..> ArquivoJson
    RepositorioEstado ..> ArquivoJson
```

No supervisório (Python), `app.py` usa `LeitorTelemetria` (cria `Telemetria`),
`MonitorAquisicao` (cria `Diagnostico`) e `RepositorioHistorico` (guarda e devolve
`RegistroHistorico` no SQLite, padrão Repository).

As duas políticas se comportam de forma diferente: com o nível em 58 % e a bomba ligada, o
liga-desliga mantém 100 % (histerese) e o proporcional pede 53,3 %. Observer foi avaliado
para os alarmes e não foi adotado ([docs/ARQUITETURA.md](docs/ARQUITETURA.md), seção 7).

## 7. Testes e cobertura

```bash
make test ETAPA=03 PYTHON=.venv/bin/python        # suíte completa: professor + autorais
make cobertura ETAPA=03 PYTHON=.venv/bin/python   # relatórios em build/relatorios/
```

- `make test` roda os testes do professor, 12 executáveis autorais C++
  (`tests/cpp/autorais_*.cpp`) e 56 casos autorais Python (`tests/autorais_*.py`).
- `make cobertura` gera `build/relatorios/cpp/index.html` e `build/relatorios/python/index.html`.

**Análise da cobertura** (08/12/2026, commit `c26422b`; a CI mede os mesmos números):

| Parte | Linhas | Ramos | Lacunas e por quê |
|---|---|---|---|
| Python autoral (`supervisor/`) | 99,5 % (427 de 429) | 97,1 % (101 de 104; 3 ramos parciais) | `app.py` linha 17 (`sys.path.insert`: os testes já põem a raiz no caminho) e o ramo falso de `if __name__ == "__main__"`; `telemetria.py` linha 89 (`KeyError` de `Telemetria.leitura`, inalcançável porque o leitor exige um nível e uma temperatura) |
| C++ autoral (`controlador/`, sem `vendor/`) | 95,2 % (654 de 687) | 52,0 % (1.088 de 2.092) | `main.cpp` com 57 %: o Makefile não liga o `main` aos testes autorais; o modo contínuo e o `--ajuda` foram conferidos à mão com a planta real (matriz abaixo). `telemetria.cpp` com 87,5 %: as linhas "faltando" (35, 40, 42 e 48) são continuações das listas de inicialização do JSON, que o gcov atribui à primeira linha; os testes conferem todos os campos publicados |

O relatório do coverage.py também lista a planta do professor (`planta/simulador.py`), e a linha
TOTAL dele (98 %, com 134 ramos) soma a planta ao nosso código. A planta não conta como evidência
do código autoral (seção 8 do enunciado), por isso a tabela traz só o `supervisor/`. Juntando
linhas e ramos, como o coverage.py calcula o percentual de cada arquivo, o `supervisor/` fica
em 99 %.

Muitos dos ramos C++ não cobertos são ramos de exceção que o compilador gera (por exemplo,
falha de alocação ao montar `std::string`), e não decisões do nosso código. Cobertura mostra o
que foi executado, não que o resultado está certo: por isso cada teste foi conferido também
introduzindo um defeito de propósito e vendo o teste falhar (registrado no `AI_LOG.md`).
- A matriz abaixo liga cada objeto e método ao requisito, ao caso (comum, fronteira ou falha),
  ao resultado esperado, ao teste e à lacuna conhecida.

## 8. Persistência

O supervisório guarda cada aquisição lida em `dados/historico.sqlite3`, com chave primária
`(sessao, ciclo)` e `INSERT OR IGNORE`. Por isso a atualização da tela a cada segundo não duplica
linhas, e o histórico continua lá depois de reiniciar a tela. A tela consulta por sessão (os últimos
N ciclos), desenha os gráficos de nível e temperatura e exporta para CSV exatamente os registros
consultados. O controlador guarda em `controlador_estado.json` só o necessário para continuar:
último ciclo processado, último comando e memória da política.

## 9. Divisão de trabalho

| Integrante | GitHub | O que fez |
|---|---|---|
| Eduardo | `eduardonovoletti` | etapa 00 (ambiente, cenário, arquitetura e UML, [PR #1](https://github.com/eduardonovoletti/poo-planta-controle/pull/1)); etapa 01 (aquisição, gravação atômica, telemetria e CLI em C++, [PR #2](https://github.com/eduardonovoletti/poo-planta-controle/pull/2)); passagem para a etapa 02 (correção do CENARIO, matriz de testes e guia `docs/PASSAGEM_ETAPA_02.md`); revisão das PRs #3 e #4; etapa 04 (README final, roteiro da demonstração e ajustes da tela: hora de Brasília e confirmação do comando anterior, [PR #5](https://github.com/eduardonovoletti/poo-planta-controle/pull/5)) |
| Fabio | `fabiosegundo-wq` | etapa 02 (políticas, comandos com confirmação e expiração, alarmes e estado do controlador, [PR #3](https://github.com/eduardonovoletti/poo-planta-controle/pull/3)); etapa 03 (supervisório Streamlit, histórico SQLite e CSV, [PR #4](https://github.com/eduardonovoletti/poo-planta-controle/pull/4)); revisão das PRs #1, #2 e #5; ajustes apontados nessa revisão e relatório final ([docs/RELATORIO.pdf](docs/RELATORIO.pdf)) |

Todo o trabalho foi reunido no fork do Eduardo: o Fabio entrou como colaborador e abriu as PRs
das suas etapas para a `main` desse fork. Os commits de cada um mantêm a autoria, e as
revisões estão registradas nas PRs. O Eduardo comentou a #3, que já estava integrada, e aprovou
a #4 antes do merge. O Fabio revisou a #1, a #2 e a #5 em comentários, porque as três já estavam
integradas. O uso de IA de cada etapa está no [AI_LOG.md](AI_LOG.md).

## 10. Limitações

- A dinâmica da planta é didática, sem calibração física, e o estado seguro é só zerar os atuadores.
- Os arquivos guardam só o estado mais recente (snapshot). Se um leitor for mais lento que a
  planta, ciclos podem faltar no histórico; ele não promete ser completo.
- O histórico só registra o que a tela leu enquanto estava aberta.
- A idade do dado usa o relógio local, então planta, controlador e tela precisam rodar na mesma máquina.
- A gravação atômica não usa `fsync`: protege contra leitura pela metade, não contra queda de energia.
- O controlador recusa campos extras no `planta.json`; uma versão nova da planta exige atualizar o controlador.
- Os parâmetros das políticas são fixos no código, e não há comandos manuais pela tela (o
  enunciado não os exige).
- Sem a extensão por TCP: a comunicação é só por arquivos.

## 11. Matriz de testes autorais

Tipo de caso: **C** = comum, **F** = fronteira, **X** = falha.
Os testes C++ ficam em `tests/cpp/autorais_<arquivo>.cpp`; a coluna "Teste" indica
`<arquivo>::<função>`. Os testes Python ficam em `tests/autorais_<arquivo>.py` e aparecem como
`<arquivo>.py::<método>`. Todos rodam com `make test`.

| Objeto/método | Requisito | Caso | Resultado esperado | Teste | Tipo | Lacuna conhecida |
|---|---|---|---|---|---|---|
| `Medicao` construtor | 2, 6 | `LT-01 nivel 48.5 % operando` | os 5 campos preservados | `medicao::testaLeituraValidaPreservaDados` | C | — |
| `Medicao` construtor | 6 | valores 0 e 100 | aceitos | `medicao::testaExtremosDaFaixaSaoAceitos` | F | — |
| `Medicao` construtor | 6 | −0,1, 100,1, NaN, infinito | `invalid_argument` | `medicao::testaValorInvalidoERecusado` | X | — |
| `Medicao` construtor | 6 | nível em `C`, temperatura em `%`, tipo `pressao`, status `falha`, tag vazia | `invalid_argument` | `medicao::testaDadosIncoerentesSaoRecusados` | X | — |
| `Atuacao` construtor | 2 | bomba 75, aquecedor 20 | valores preservados | `atuacao::testaValoresSaoPreservados` | C | — |
| `Atuacao` construtor | 2 | 0 e 100 nos dois atuadores | aceitos | `atuacao::testaExtremosSaoAceitos` | F | — |
| `Atuacao` construtor | 6 | −0,1, 100,1 e NaN em cada atuador | `invalid_argument` | `atuacao::testaValoresInvalidosSaoRecusados` | X | — |
| `Aquisicao` construtor e consultas | 5 | aquisição igual à da planta (seed 7, ciclo 3) | campos preservados; `medicao("nivel")` = 47,004 | `aquisicao::testaAquisicaoValidaPreservaDados` | C | — |
| `Aquisicao::mesmaIdentidade` | 6 (repetição, reinício) | mesma sessão/ciclo; outra sessão com o mesmo ciclo; outro ciclo com o mesmo timestamp | só o primeiro é `true` | `aquisicao::testaIdentidadePorSessaoECiclo` | C/F | — |
| `Aquisicao` construtor | 5 | ciclo 1 e 0; `ultimo_comando` −1; `motivo_seguro` null | 1 e null aceitos; 0 e −1 recusados | `aquisicao::testaFronteirasDeCicloEComando` | F | — |
| `Aquisicao` construtor | 2, 6 | sem temperatura; nível duplicado; sem leituras | `invalid_argument` | `aquisicao::testaConjuntoDeMedicoesIncompletoERecusado` | X | — |
| `Aquisicao` construtor | 5, 6 | versão 2; sessão vazia; motivo desconhecido | `invalid_argument` | `aquisicao::testaEnvelopeInvalidoERecusado` | X | — |
| `Aquisicao::converterTimestamp` | 5, 6 | `1970-01-01T00:00:10Z`; 29/02/2024; sem `T`/`Z`; 30/02; hora 24; vazio | 10 s; aceito; demais recusados | `aquisicao::testaTimestamp` | C/F/X | — |
| `Aquisicao::medicao` | — | tipo ausente | `out_of_range` | — | X | não testado: inalcançável para `nivel`/`temperatura` por causa da invariante do construtor |
| `LeitorAquisicao::ler` | 5 | `planta.json` real em pasta temporária | `Aquisicao` com os mesmos dados | `leitor_aquisicao::testaArquivoValidoViraAquisicao` | C | — |
| `LeitorAquisicao::converter` | 5 | `null` em erro/motivo; inteiro 75 em atuador | aceitos | `leitor_aquisicao::testaNulosEInteirosPermitidos` | F | — |
| `LeitorAquisicao::ler` | 6 (ausente, JSON inválido) | `{`, `null`, `[]`, `{}`, vazio, arquivo ausente | `ErroAquisicao` | `leitor_aquisicao::testaDocumentosInvalidosSaoRecusados` | X | — |
| `LeitorAquisicao::converter` | 6 (tipo incompatível) | `"3"`, `3.0`, `true` como inteiro; `"48.5"`, `true`, `null` como número; e outros | `ErroAquisicao` | `leitor_aquisicao::testaTiposErradosSaoRecusados` | X | — |
| `LeitorAquisicao::converter` | 5, 6 | campo faltando; campo extra na raiz, na leitura e nos atuadores | `ErroAquisicao` | `leitor_aquisicao::testaCamposFaltandoOuExtrasSaoRecusados` | X | — |
| `LeitorAquisicao::converter` | 6 (unidade/valor) | nível 150; sem temperatura; versão 2; bomba −1 | `ErroAquisicao` | `leitor_aquisicao::testaRegrasDeValorViramErroAquisicao` | X | — |
| `ArquivoJson::gravarAtomico` + `ler` | 5 | gravar e ler de volta | documento igual; sem temporário sobrando | `arquivo_json::testaGravarELerDeVolta` | C | sem `fsync`: não protege contra queda de energia |
| `ArquivoJson::gravarAtomico` | 5 | segunda gravação | substitui o documento inteiro | `arquivo_json::testaSegundaGravacaoSubstitui` | C | — |
| `ArquivoJson::gravarAtomico` | 6 | texto não UTF-8 | erro; documento anterior preservado | `arquivo_json::testaFalhaPreservaDocumentoAnterior` | X | — |
| `ArquivoJson::gravarAtomico` | 6 | pasta inexistente; destino é uma pasta | erro; destino intacto; sem temporário | `arquivo_json::testaDestinoImpossivel` | X | — |
| `ArquivoJson::ler` | 6 | arquivo ausente; JSON cortado | `ErroArquivoJson` | `arquivo_json::testaLeituraInvalida` | X | — |
| `Telemetria::montar` | 5 | aquisição válida | 9 campos iguais à origem | `telemetria::testaPreservaCamposDeOrigem` | C | — |
| `Telemetria::montar` | 5 | atuadores 75/20 na aquisição | telemetria publica 75/20 (observado) | `telemetria::testaAtuadoresSaoOsObservados` | C | — |
| `Telemetria::montar` | 5, 7 | sem alarmes ativos e sem comando | `alarmes == []`; `comando_solicitado` null; 11 campos | `telemetria::testaAlarmesExistemVazios` | F | — |
| `Telemetria::montar` | 5, 7 | `NIVEL_BAIXO` e `TEMP_ALTA` | lista com `codigo`, `mensagem`, `severidade`, na ordem; atuadores observados intactos | `telemetria::testaAlarmesSaoPublicados` | C | — |
| `Telemetria::montar` | 5, 8 | comando 5 pendente, aquisição com atuadores 75/20 e `ultimo_comando` 4 | `comando_solicitado` com id, ciclo, atuadores 100/0 e situação; `atuadores` e `ultimo_comando` continuam os da planta | `telemetria::testaComandoSolicitadoSeparadoDoObservado` | C | — |
| `Telemetria::montar` | 5 | `null` em erro/motivo | continuam `null` | `telemetria::testaNulosContinuamNulos` | F | — |
| `Controlador::processarCiclo` | 1, 5 | aquisição válida | `Processado`; telemetria publicada | `controlador::testaAquisicaoValidaPublicaTelemetria` | C | — |
| `Controlador::processarCiclo` | 6 (repetição, reinício) | mesmo ciclo; ciclo novo; sessão nova com o mesmo ciclo | `Repetido` sem regravar; os outros `Processado` | `controlador::testaRepeticaoECicloNovo` | C/F | — |
| `Controlador::processarCiclo` | 6 | ausente, `{`, `null`, `[]`, `{}` | `ErroAquisicao`; telemetria anterior preservada | `controlador::testaEntradaInvalidaPreservaTelemetria` | X | — |
| `Controlador::processarCiclo` | 6 (recuperação) | arquivo truncado e depois válido | recupera e publica | `controlador::testaRecuperacaoAposArquivoInvalido` | X/C | — |
| `OpcoesCli::interpretar` | 1 | `--dados dados --uma-vez` em qualquer ordem | opções reconhecidas | `opcoes_cli::testaFormaDoContrato` | C | — |
| `OpcoesCli::interpretar` | 1 | sem `--uma-vez` | modo contínuo, 500 ms | `opcoes_cli::testaModoContinuoPadrao` | C | — |
| `OpcoesCli::interpretar` | 1 | intervalo 50, 60000, 49, 60001 | os dois primeiros aceitos | `opcoes_cli::testaLimitesDoIntervalo` | F | — |
| `OpcoesCli::interpretar` | 1 | sem argumentos, sem `--dados`, opção desconhecida, intervalo inválido | `ErroArgumentos` | `opcoes_cli::testaArgumentosInvalidos` | X | — |
| `OpcoesCli::interpretar` | 1 | só `--ajuda` | aceito sem `--dados` | `opcoes_cli::testaAjudaDispensaDados` | F | o texto de ajuda em si não é verificado |
| `OpcoesCli::interpretar` | 1, 3 | sem `--politica`; `proporcional`; `liga-desliga` em outra posição; sem nome; `pid`; `Proporcional` | padrão `liga-desliga`; os dois nomes aceitos; os três últimos `ErroArgumentos` | `opcoes_cli::testaPolitica` | C/X | — |
| `main.cpp` | 1, 6 | modo contínuo, `--ajuda`, `--politica`, retornos 0/1/2, aviso de obsoleta | conforme `ARQUITETURA.md` | testes de contrato do professor (`--uma-vez`) e verificação manual com a planta real | C/X | o Makefile não liga `main.o` aos testes autorais |
| `Alarme`, `RegraLimite`, `AvaliadorAlarmes::doCenario` | 7 | nível 60 e 40 °C; nível 15 e 52 °C; nível 95 | nenhum; `NIVEL_BAIXO` + `TEMP_ALTA` em ordem, com severidade; só `NIVEL_ALTO` | `alarmes::testaAlarmesDoCenario` | C | — |
| `RegraLimite::violada` | 7 | 19,9 / 20,0 / 20,1; 89,9 / 90,0 / 90,1; 49,9 / 50,0 / 50,1 | limite inclusivo: o valor no limite ativa | `alarmes::testaLimitesInclusivos` | F | — |
| `RegraLimite::avaliar` | 7 | regra ≤ 30 °C criada no teste | gera o alarme com os dados da regra | `alarmes::testaRegraParametrizada` | C | — |
| `RegraLimite`, `Alarme`, `AvaliadorAlarmes` construtores | 7 | grandeza `pressao`; limite NaN; severidade `grave`/`Critico`; código ou mensagem vazios; código repetido | `invalid_argument` | `alarmes::testaDadosInvalidosSaoRecusados` | X | — |
| `PoliticaLigaDesliga::decidir` | 3, 4 | 50/25 → 58/40 → 66/43 → 58/40 | 100/100; mantém; 0/0; mantém | `politicas::testaLigaDesligaComHisterese` | C | — |
| `PoliticaLigaDesliga::decidirAtuador` | 3, 4 | 54,9 / 55,0 / 65,0 / 65,1 | bordas pertencem à faixa e mantêm a decisão | `politicas::testaBordasDaFaixa` | F | — |
| `PoliticaLigaDesliga::restaurar`/`memoria` | 3, 4 | memória 100/0; memória nula | mantém 100/0 na faixa; sem memória parte de 0/0 | `politicas::testaMemoriaDoLigaDesliga` | C | — |
| `PoliticaProporcional::decidir` | 3, 4 | nível 58, 62 e 60; temperatura 40 | 53,3; 13,3; base 33,3; base 53,3 | `politicas::testaProporcionalExemplosDoCenario` | C | — |
| `PoliticaProporcional::calcular` | 3, 4 | 50/25 e 70/50 | limitado a 100 e a 0 | `politicas::testaProporcionalLimitado` | F | — |
| `PoliticaControle::criar` + as duas políticas | 3, 4 | nível 58 % com a bomba ligada, nas duas políticas | liga-desliga 100 %; proporcional 53,3 % (duas vezes, sem memória) | `politicas::testaEstrategiasDiferentesMesmaLeitura` | C | — |
| construtores das políticas, `criar` | 3, 6 | faixa invertida, vazia, > 100, NaN; kp negativo; base 101; alvo NaN; `pid`; nome vazio | `invalid_argument` | `politicas::testaParametrosInvalidos` | X | — |
| `ComandoAtuacao::paraContrato` | 4, 5 | sessão `s1`, id 7, ciclo 12, 75/20 | documento exato do contrato; id inteiro; pendente; ciclo de emissão preservado | `comandos::testaDocumentoDoContrato` | C | — |
| `ComandoAtuacao::acompanhar` (confirmação) | 4, 5 | `ultimo_comando` 6, 7, 0 depois; 9 | 6 não confirma; 7 confirma; não volta a pendente; 9 confirma | `comandos::testaConfirmacao` | F | — |
| `ComandoAtuacao::acompanhar` (expiração pela planta) | 5, 6 | confirmado e `comando_expirado` com `ultimo_comando` 7; depois 8; outro com `ultimo_comando` 8 | expira; expirado é final; não expira se a planta já aceitou um id posterior | `comandos::testaExpiracaoInformadaPelaPlanta` | C/F | — |
| `ComandoAtuacao::acompanhar` (prazo) | 5, 6 | pendente emitido no ciclo 10, observado nos ciclos 14, 15 e 16 | 4 ciclos: pendente; 5 ciclos: expirado; aceite tardio não desfaz | `comandos::testaPendenteExpiraNoPrazo` | F | — |
| `ComandoAtuacao` construtor, `situacaoDoTexto` | 4, 6 | id 0 e −3; sessão vazia; ciclo de emissão 0; `PENDENTE`; ida e volta das três situações | `invalid_argument`; textos consistentes | `comandos::testaComandoInvalido` | X | — |
| `GerenciadorComandos::observar`/`emitir` | 4, 5 | três aquisições com `ultimo_comando` 0, 1, 1 | ids 1, 2, 3; confirma o 1; o 2 fica pendente | `comandos::testaSequenciaDeComandos` | C | — |
| `GerenciadorComandos::observar` | 5, 6 | comando 4 confirmado; aquisição com `comando_expirado` | comando 4 expirado; próximo id 5 | `comandos::testaGerenciadorObservaExpiracao` | C | — |
| `GerenciadorComandos::emitir` | 4, 6 | emitir sem observar; segundo comando na mesma aquisição | `logic_error`; último comando intacto | `comandos::testaUmComandoPorAquisicao` | X | — |
| `GerenciadorComandos::observar` | 4, 6 (reinício) | comando salvo da sessão `antiga`, aquisição da sessão `nova` | descarta e recomeça no id 1 | `comandos::testaSessaoNovaRecomeca` | F | — |
| `GerenciadorComandos::emitir` | 4, 6 (reinício) | salvo 7 e aceito 3; salvo 2 e aceito 9; sem estado e aceito 4 | 8; 10; 5 | `comandos::testaReconciliacaoDoId` | F | — |
| `RepositorioEstado::salvar`/`carregar` | 4 | estado completo salvo e lido por outra instância | todos os campos iguais; sem aviso | `repositorio_estado::testaSalvarECarregar` | C | — |
| `RepositorioEstado::carregar` | 4 | arquivo ausente; estado inicial salvo; só política sem memória | estado inicial sem aviso; memória nula | `repositorio_estado::testaEstadoInicial` | F | — |
| `RepositorioEstado::carregar` | 4, 6 | 20 arquivos inválidos (vazio, `{`, `null`, campo faltando/extra, tipos errados, id 0, ciclo de emissão ausente ou 0, bomba 150, situação desconhecida...) | estado inicial com aviso, sem exceção; salvar volta a funcionar | `repositorio_estado::testaArquivoInvalidoVoltaAoInicial` | X | — |
| `RepositorioEstado::salvar` | 4, 6 | destino é uma pasta | `ErroArquivoJson` | `repositorio_estado::testaSalvarEmDestinoImpossivel` | X | — |
| `Controlador::processarCiclo` | 5 | nível 50 e 25 °C | `comando_planta.json` exato (id 1, 100/100); estado gravado | `controlador::testaCicloEmiteComando` | C | — |
| `Controlador::processarCiclo` | 5, 6 (repetição) | segunda instância (outra execução `--uma-vez`) no mesmo ciclo | `Repetido`; comando idêntico | `controlador::testaOutraExecucaoNaoRenovaComando` | C | — |
| `Controlador::processarCiclo` | 5 | `ultimo_comando` 0, 1 e 9 em três execuções | ids 1, 2 (pendente) e 10 | `controlador::testaConfirmacaoEProximoId` | C/F | — |
| `Controlador::obsoleta` e `processarCiclo` | 6 (dados antigos) | idade 3 s; 3,001 s; timestamp no futuro | 3 s emite; 3,001 s é `Obsoleta`: telemetria sim, comando não, ciclo registrado | `controlador::testaObsolescencia` | F | — |
| `Controlador::processarCiclo` | 4, 6 (reinício) | sessão `s1` com ids 1 e 2, depois sessão `s2` | comando da `s2` com id 1 | `controlador::testaSessaoNovaRecomecaIds` | F | — |
| `Controlador::processarCiclo` | 3, 4 | liga-desliga em 50 → 58; proporcional em 58; liga-desliga em 58 | 100 (lembra); 53,3; 0 (memória de outra política não vale) | `controlador::testaMemoriaDaPoliticaEntreExecucoes` | C | a checagem do nome da política não é distinguível com as políticas atuais (só o liga-desliga tem memória); defeito de propósito nela não é detectado |
| `Controlador::processarCiclo` | 7 | nível 15 e 52 °C | telemetria com `NIVEL_BAIXO` e `TEMP_ALTA` | `controlador::testaAlarmesNaTelemetria` | C | — |
| `Controlador::processarCiclo` | 4, 6 | `controlador_estado.json` quebrado, `ultimo_comando` 4 | processa; aviso; id 5; estado regravado | `controlador::testaEstadoInvalidoRecomeca` | X | — |
| `Controlador::processarCiclo` | 5, 8 | ciclo 1 (`ultimo_comando` 0), ciclo 2 (1), ciclo 3 obsoleto (2) | telemetria: pede 1 pendente; planta confirmou 1 e pede 2; sem comando novo, mostra o 2 confirmado | `controlador::testaTelemetriaMostraComandoEConfirmacao` | C | — |
| `Controlador::processarCiclo` | 5, 6 | comando 2 aceito; controlador volta com `comando_expirado` (dado velho e depois novo) | comando 2 expirado na telemetria; depois retoma com id 3 | `controlador::testaExpiracaoAposPausaDoControlador` | C/F | — |
| `Controlador` construtor | 6 | política nula | `invalid_argument` | `controlador::testaPoliticaNulaRecusada` | X | — |
| `LeitorTelemetria::converter` | 5, 8 | telemetria do controlador (sessão, ciclo 3, 48,5 % / 26,2 °C, 75/20, comando 3) | todos os campos preservados; timestamp em UTC | `telemetria.py::test_telemetria_valida_preserva_os_dados` | C | — |
| `LeitorTelemetria::converter` | 7, 8 | `NIVEL_BAIXO` crítico e `TEMP_ALTA` aviso | lidos na ordem, com severidade | `telemetria.py::test_alarmes_sao_lidos_na_ordem` | C | — |
| `LeitorTelemetria::converter` | 5 | sem `comando_solicitado`; com ele nulo | aceitos (o teste do professor não tem o campo) | `telemetria.py::test_sem_comando_solicitado_e_aceita` | F | — |
| `LeitorTelemetria::converter` | 6 | valores 0 e 100, ciclo 1; −0,001 e 100,001 | extremos aceitos; fora da faixa recusados | `telemetria.py::test_fronteiras_de_valores` | F | — |
| `LeitorTelemetria::converter` | 6 (tipo incompatível) | 21 casos: versão `true`/2, ciclo `"3"`/3.0/0, sessão vazia, bomba `"75"`/`true`, atuador extra, atuadores como lista, leituras como objeto, motivo desconhecido, alarme incompleto, situação `recusado`, comando id 0 ou bomba 101... | `ErroTelemetria` | `telemetria.py::test_tipos_errados_sao_recusados` | X | — |
| `LeitorTelemetria::converter` | 6 (unidade/tipo) | nível em `C`, temperatura em `%`, `pressao`, status `falha` com valor nulo, tag vazia, sem temperatura, nível duplicado, campo extra, lista vazia, item que não é objeto | `ErroTelemetria` | `telemetria.py::test_leituras_incoerentes_sao_recusadas` | X | — |
| `LeitorTelemetria::converter` | 5, 6 | cada um dos 10 campos obrigatórios faltando; campo desconhecido | `ErroTelemetria` | `telemetria.py::test_campos_faltando_ou_extras_sao_recusados` | X | — |
| `LeitorTelemetria::converter_timestamp` | 6 | 29/02/2024; sem `T`, sem `Z`, mês sem zero, 30/02, hora 24, vazio, número | o primeiro aceito; os demais recusados | `telemetria.py::test_timestamp_fora_do_formato_e_recusado` | F/X | — |
| `LeitorTelemetria::ler` | 6 (ausente, JSON inválido) | ausente, `{`, vazio, `null`, `[]`, `{}`, texto, `NaN`, `Infinity`, bytes não UTF-8 | `ErroTelemetria` ("ausente" no primeiro) | `telemetria.py::test_documentos_invalidos_e_arquivo_ausente` | X | — |
| `LeitorTelemetria::ler` | 5 | arquivo válido | mesma `Telemetria` que `converter` | `telemetria.py::test_ler_arquivo_valido` | C | — |
| `Telemetria::leitura` | — | tipo ausente | `KeyError` | — | X | não testado: inalcançável para `nivel`/`temperatura`, porque o leitor exige exatamente uma leitura de cada |
| `Telemetria::confirmacao` | 5, 8 | comando 3 com `ultimo_comando` 2 | `aguardando`, texto com #3 e #2 | `telemetria.py::test_planta_ainda_nao_aceitou` | C | — |
| `Telemetria::confirmacao` | 5, 8 | `ultimo_comando` 3 e 4 para o comando 3 | `confirmado` (o limite é `>=`) | `telemetria.py::test_ultimo_comando_igual_ao_id_confirma` | F | — |
| `Telemetria::confirmacao` | 5, 6, 8 | comando 3 `expirado` com `ultimo_comando` 3 | `expirado` prevalece sobre confirmado | `telemetria.py::test_expirado_prevalece` | C | — |
| `Telemetria::confirmacao` | 8 | sem comando | `sem_comando` | `telemetria.py::test_sem_comando` | F | — |
| `Telemetria::idade` | 8 | agora; +2,5 s | 0 s; 2,5 s | `diagnostico.py::test_idade_conta_desde_o_timestamp` | C | — |
| `Telemetria::idade`, `MonitorAquisicao::avaliar` | 6, 7 | timestamp 10 s no futuro | idade 0; sem diagnóstico | `diagnostico.py::test_timestamp_no_futuro_conta_como_idade_zero` | F | — |
| `MonitorAquisicao::obsoleta` | 6, 7 (dados antigos) | 2,999 / 3,0 / 3,001 s | só 3,001 s é obsoleta (estrito) | `diagnostico.py::test_limite_de_obsolescencia_e_estrito` | F | — |
| `MonitorAquisicao::avaliar` | 7 | 3 s; 10 s | nada; `AQUISICAO_OBSOLETA` aviso com "10.0 s" | `diagnostico.py::test_obsoleta_gera_diagnostico` | C | — |
| `MonitorAquisicao::indisponivel` | 6, 7 | `ErroTelemetria("telemetria.json ausente")` | `AQUISICAO_INDISPONIVEL` crítico com o motivo | `diagnostico.py::test_indisponivel_leva_o_motivo` | C | — |
| `MonitorAquisicao` construtor | 7 | limite 10 (10 s e 10,5 s); 0, −1, NaN, infinito, `"3"`, `True` | 10,5 s obsoleta; inválidos `ValueError` | `diagnostico.py::test_limite_configuravel_e_validado` | F/X | — |
| `RepositorioHistorico::registrar`/`consultar` | 9 | telemetria com 2 alarmes e comando | registro igual campo a campo; alarmes `NIVEL_BAIXO;TEMP_ALTA` | `historico.py::test_registro_guarda_os_campos_da_telemetria` | C | — |
| `RegistroHistorico::de_telemetria` | 9 | sem comando e sem alarmes | `comando_id` e situação nulos; alarmes vazio | `historico.py::test_sem_comando_e_sem_alarme` | F | — |
| `RepositorioHistorico::registrar` | 9 (sem duplicar) | mesmo par 6 vezes; depois com nível 99 | `True` só na primeira; 1 linha; primeiro valor (50) preservado | `historico.py::test_mesma_sessao_e_ciclo_nao_duplica` | F | — |
| `RepositorioHistorico::registrar`/`contar` | 6 (reinício), 9 | s1 ciclos 1 e 2; s2 ciclo 1 | 3 linhas; 2 em s1 e 1 em s2 | `historico.py::test_ciclo_novo_e_sessao_nova_sao_registrados` | C | — |
| `RepositorioHistorico::consultar` | 9 | ciclos 3, 1, 2 registrados fora de ordem; sessão inexistente | ciclos 1, 2, 3 com os níveis certos; lista vazia | `historico.py::test_consulta_por_sessao_em_ordem_de_ciclo` | C | — |
| `RepositorioHistorico::consultar` | 9 | 5 ciclos; últimos 2, 1, 5, 50; 0, −1, 2.0, `True` | [4, 5]; [5]; 5; 5; inválidos `ValueError` | `historico.py::test_ultimos_limita_aos_mais_recentes` | F/X | — |
| `RepositorioHistorico::sessoes` | 9 | vazio; antiga e nova; antiga recebe outro ciclo | []; nova primeiro; antiga primeiro | `historico.py::test_sessoes_da_mais_recente_para_a_mais_antiga` | C | — |
| `RepositorioHistorico` construtor | 9 (reiniciar a tela) | outra instância no mesmo arquivo | ciclos 1 e 2 lidos; registrar o 2 de novo não duplica | `historico.py::test_historico_persiste_apos_reabrir` | C | — |
| `RepositorioHistorico` construtor | 6, 9 | arquivo que não é SQLite; pasta que é arquivo | `ErroHistorico`; arquivo intacto | `historico.py::test_arquivo_que_nao_e_banco_gera_erro_historico`, `test_pasta_impossivel_gera_erro_historico` | X | — |
| esquema do banco | 9 | `PRAGMA table_info` | chave primária (sessao, ciclo) | `historico.py::test_chave_primaria_no_banco` | C | — |
| `exportar_csv` | 9 | consulta s1 últimos 2 (com s2 no banco) | cabeçalho + só ciclos 3 e 4 de s1 | `historico.py::test_csv_tem_cabecalho_e_os_registros_consultados` | C | — |
| `exportar_csv` | 9 | nulos; lista vazia; sessão com vírgula e aspas | campos vazios; só cabeçalho; texto escapado e relido igual | `historico.py::test_campos_nulos_viram_vazio_e_sem_registros_so_cabecalho`, `test_sessao_com_virgula_e_aspas_e_escapada` | F | — |
| `app.py` (tela) | 8 | telemetria recente, comando 3 aceito | tabela de leituras exata; atuação observada 75/20 e solicitada 100/0; "Planta confirmou o comando #3."; idade 0,0 s; nenhum aviso | `tela.py::test_mostra_leituras_unidades_atuacao_e_confirmacao` | C | — |
| `app.py` (tela) | 5, 8 | comando 3 com `ultimo_comando` 2 | "Comando #3 aguardando a planta (último aceito: #2)." e "Planta confirmou o comando anterior, #2." | `tela.py::test_comando_aguardando_confirmacao` | C | — |
| `app.py` (tela) | 5, 8 | comando 3 com `ultimo_comando` 0 (nenhum aceito) | aguardando, sem a mensagem de comando anterior confirmado | `tela.py::test_primeiro_comando_sem_anterior_confirmado` | F | — |
| `app.py` (tela) | 8 | timestamps `12:00:00Z` e `01:30:00Z` | hora local (Brasília) 09:00:00 e 22:30:00 (dia anterior); UTC completo na legenda | `tela.py::test_hora_local_de_brasilia` | C/F | — |
| `app.py` (tela) | 5, 9 | ciclos 1 a 3, cada um emitindo o comando do ciclo e com `ultimo_comando` do anterior | coluna `confirmado` sim, sim, aguardando; sem `comando_situacao` na tabela | `tela.py::test_historico_mostra_confirmacao_pelos_ciclos_seguintes` | C | — |
| `confirmacoes` | 5, 9 | modo contínuo (comando n, `ultimo_comando` n−1) | sim, sim, aguardando | `historico.py::test_modo_continuo_confirma_no_ciclo_seguinte` | C | — |
| `confirmacoes` | 5, 9 | `ultimo_comando` posterior igual ao id; ciclo sem comando | sim; vazio | `historico.py::test_fronteira_ultimo_comando_igual_ao_id_confirma` | F | — |
| `confirmacoes` | 5, 6, 9 | id 5 nunca aceito (`ultimo_comando` fica 4); sessões diferentes; lista vazia | nao; sessões não se misturam (aguardando); [] | `historico.py::test_comando_nao_aceito_e_ciclo_sem_comando`, `test_sessoes_nao_se_misturam` | X/F | — |
| `app.py` (tela) | 5, 6, 8 | comando 3 `expirado` e `motivo_seguro` `comando_expirado` | aviso "Comando #3 expirou..." e aviso de estado seguro | `tela.py::test_comando_expirado_e_avisado` | C | — |
| `app.py` (tela) | 7, 8 | `NIVEL_BAIXO` crítico e `TEMP_ALTA` aviso; sem alarmes | erro e aviso com código e mensagem; "Nenhum alarme ativo." | `tela.py::test_alarmes_aparecem_com_severidade`, `test_sem_alarmes` | C | — |
| `app.py` (tela) | 6, 7, 8 | timestamp 30 s atrás | aviso `AQUISICAO_OBSOLETA`; leituras ainda visíveis; idade ≥ 30 s | `tela.py::test_telemetria_antiga_gera_aquisicao_obsoleta` | C | — |
| `app.py` (tela) | 8 | `motivo_seguro` `sem_arquivo` | aviso de estado seguro | `tela.py::test_estado_seguro_da_planta_e_avisado` | C | — |
| `app.py` (tela) | 6, 7, 9 | ciclo 7 registrado; depois `{` e `{"versao": 1}` | erro `AQUISICAO_INDISPONIVEL`; sem leitura atual; histórico continua só com o ciclo 7 | `tela.py::test_telemetria_invalida_mostra_indisponivel_e_preserva_historico` | X | — |
| `app.py` (tela) | 9 (sem duplicar) | 4 execuções e uma tela reiniciada no mesmo ciclo | 1 linha no banco e na tabela | `tela.py::test_atualizar_a_tela_nao_duplica_registros` | F | — |
| `app.py` (tela) | 8, 9 | ciclos 1 a 3 | histórico com os 3; gráfico de nível e de temperatura; botão "Exportar CSV desta consulta" | `tela.py::test_historico_graficos_e_exportacao` | C | o conteúdo do CSV baixado pela tela não é lido no teste (o `AppTest` só expõe o link); o conteúdo é testado em `exportar_csv` com a mesma consulta |
| `app.py` (tela) | 6 (reinício), 9 | sessões "antiga" (3 ciclos) e "nova" (2) | "nova" selecionada; trocar para "antiga" mostra 3; últimos 2 mostra [2, 3] | `tela.py::test_consulta_por_sessao_e_quantidade` | C | — |
| `app.py` (tela) | 6 (reinício), 8, 9 | a mesma tela aberta enquanto a planta reinicia com "segunda" e depois "terceira"; no meio, o operador escolhe "primeira" | o seletor passa sozinho para "segunda" e para "terceira"; a escolha de "primeira" continua depois de um ciclo novo da mesma sessão | `tela.py::test_historico_segue_a_sessao_nova_da_planta` | C | — |
| `app.py` (tela) | 6, 9 | `historico.sqlite3` corrompido | erro "Histórico indisponível" sem exceção; leituras continuam | `tela.py::test_historico_corrompido_nao_derruba_a_tela` | X | — |
| `app.py` (tela) | 6, 9 | banco que abre, mas com a tabela `aquisicoes` de outro esquema | erros "Falha ao registrar no histórico" e "Falha ao consultar o histórico" sem exceção; leituras continuam | `tela.py::test_historico_de_outro_esquema_mostra_erros_sem_cair` | X | — |
| planta → controlador C++ → telemetria → tela | 1, 5, 8, 9 | planta seed 7 + `controlador --uma-vez` em dois ciclos | comando 1 aguardando; planta aceita o 1; tela mostra os valores da planta, a atuação aplicada e o comando 2 aguardando; histórico (1, 0, 1) e (2, 1, 2) | `fluxo_completo.py::test_planta_ate_a_tela` | C | só roda por `make test`, que informa o executável do controlador |
| `app.py` atualização automática | 6, 8, 9 | `make supervisor`, controlador contínuo e planta real: 15 ciclos, 10 s parada e sessão nova; página no Edge sem janela, lida a cada 1 s pelo protocolo de depuração | ciclo e histórico acompanham a planta sem recarregar a página; `AQUISICAO_OBSOLETA` depois de 3 s parada; histórico na sessão nova; escolha manual mantida | conferência no navegador em 07/12/2026, resultados em [docs/PROCESSO.md](docs/PROCESSO.md#7-estado-atual-07122026) | C | fora do `make test`: o roteiro depende do Edge e do WSL desta máquina, e o `AppTest` executa o script uma vez por `run()`, sem esperar o temporizador do fragmento |

Os números de requisito se referem à seção 4 do enunciado: 1 processos e CLI; 2 grandezas e
atuadores; 3 interface de política e duas estratégias; 4 padrões (Strategy, Command,
Repository); 5 contrato e confirmação; 6 falhas, repetição, reinício e dados antigos;
7 alarmes e diagnósticos de aquisição; 8 tela (leituras, unidades, atuação, confirmação,
alarmes, idade e gráficos); 9 histórico SQLite sem duplicação e exportação CSV.
Os testes foram conferidos provocando defeitos de propósito e observando a falha.
Os defeitos usados em cada etapa estão no `AI_LOG.md`.

---

# Starter de POO (guia fornecido pelo docente)

Repositório-base público: `rafaelrezo/poo-planta-controle`.
Faça fork para desenvolver seu projeto. A planta de tanque é fornecida pronta;
o controlador C++ e o Streamlit são esqueletos executáveis com comportamento
incompleto identificado. A planta também pode ser usada isoladamente em aulas
de arquivos, JSON, validação e tratamento de erros.

Você começará executando a planta pronta, verá o arquivo criado e só depois
desenvolverá os outros programas. Execute os comandos no terminal, na pasta
que contém este README e o `Makefile`. Não é necessário usar Streamlit para
começar a gerar ou ler os dados.

```text
Planta pronta -> planta.json -> seu controlador C++ -> telemetria.json -> sua tela
     ^                                  |
     +---------- comando_planta.json ----+
```

## 1. O que já funciona

| Parte | Estado inicial | Responsabilidade |
|---|---|---|
| `planta/simulador.py` | pronta, testada, biblioteca padrão Python | gerar leituras e aplicar comandos |
| `controlador/main.cpp` | compila e informa que está incompleto | aquisição e controle a desenvolver |
| `supervisor/app.py` | abre uma página inicial | supervisão a desenvolver |
| `tools/enviar_comando.py` | pronto | teste manual de atuação, sem política automática |
| `docs/CONTRATO.md` | fornecido | formato, autoria dos arquivos e regras de troca |

Não há algoritmo automático de controle fornecido. Tanque, nível e temperatura
são um ponto de partida; outro contexto pode ser escolhido e documentado.
O enunciado e os critérios de avaliação são distribuídos separadamente pelo docente.

## 2. Fork e requisitos

Use Python 3.12+, compilador C++17 e GNU Make (Linux, WSL ou ambiente equivalente).
Primeiro faça fork pela interface do GitHub. Substitua `SEU_USUARIO` abaixo:

```bash
git clone https://github.com/SEU_USUARIO/poo-planta-controle.git
cd poo-planta-controle
git remote -v
git switch -c projeto/00-ambiente
make test ETAPA=00
```

Mantenha somente `origin`, apontando para seu fork. Abra todas as PRs da branch
para a `main` do próprio fork. Não adicione `upstream` nem abra PR contra a base
do professor. Preserve os commits iniciais e acrescente o trabalho da equipe.

O comando compila o C++ com avisos tratados como erros e roda os testes da planta.
Resultado esperado: `OK`. A etapa 00 confirma a infraestrutura, não o projeto pronto.
Se aparecer `command not found`, confira se Python, g++ e Make estão instalados
no terminal Linux/WSL que você está usando. `git remote -v` deve mostrar somente
`origin`, com o endereço do seu fork nas linhas de leitura e escrita.

## 3. Experimentar arquivos antes de implementar o controle

### 3.1. Gerar uma primeira aquisição

Na raiz do fork, execute este comando. Ele cria a pasta `dados` automaticamente,
simula três ciclos e encerra; você não precisa interrompê-lo:

```bash
python3 -m planta.simulador --dados dados --passos 3 --intervalo 0 --seed 7
```

| Parte do comando | O que você está pedindo |
|---|---|
| `--dados dados` | salvar os arquivos na pasta `dados` |
| `--passos 3` | executar três ciclos e encerrar |
| `--intervalo 0` | executar sem esperar entre os ciclos |
| `--seed 7` | repetir os sorteios ao repetir as mesmas condições |

A última linha começa com `ciclo=3`. Agora leia os dados gerados:

```bash
python3 tools/inspecionar.py --dados dados
```

Em uma execução inicial com esses parâmetros e sem comandos de atuação, a saída é:

```text
Ciclo: 3
LT-01: 47.004 %
TT-01: 24.25 C
Comando confirmado: 0
```

`LT-01` identifica o nível e `TT-01`, a temperatura. O zero indica que nenhum
comando foi aceito nesta sessão. A semente fixa reproduz as medições; o instante
e a identificação da sessão mudam. Para ver a estrutura completa do arquivo:

```bash
python3 -m json.tool dados/planta.json
```

| Campo que você verá | Como usá-lo |
|---|---|
| `sessao` e `ciclo` | saber se é uma aquisição nova ou um arquivo já processado |
| `timestamp` | mostrar quando a aquisição ocorreu e identificar dados antigos |
| `leituras` | obter tag, valor, unidade e estado de cada medição |
| `atuadores` | saber a atuação que a planta realmente aplicou |
| `ultimo_comando` | conferir qual solicitação já foi aceita |

O arquivo é um **snapshot**, uma fotografia do estado mais recente. Cada ciclo
substitui o conteúdo anterior; três ciclos não significam três documentos no
arquivo. O histórico será uma responsabilidade do projeto, em outro armazenamento.

**Confira antes de continuar:** você consegue localizar o valor do nível e sua
unidade no JSON, e explicar por que o arquivo termina no ciclo 3?

### 3.2. Entender como seu código utilizará esses dados

O controlador C++ deverá abrir `dados/planta.json`, validar seus campos e
representar as medições nos objetos que você criar. Depois, sua política decidirá
a atuação e publicará o comando. A telemetria validada será a entrada do Streamlit.
O controlador recebe medições da planta; ele não precisa sorteá-las novamente.

Execute o esqueleto atual:

```bash
make controlador
```

Ele mostra `CONTROLADOR INCOMPLETO`. Isso é esperado: ainda não lê a aquisição,
não publica `telemetria.json` e não controla a planta. O teste da etapa 01
mostrará o primeiro comportamento que falta implementar. O programa de inspeção
fornecido serve para entender o arquivo; a aquisição em C++ é trabalho da equipe.

### 3.3. Ver uma atuação mudar a planta

Para observar atuação, execute a planta continuamente em um terminal:

```bash
make planta
```

Em outro terminal, na mesma raiz, envie um comando manual e inspecione o arquivo
depois do próximo ciclo. Aguarde cerca de um segundo entre o envio e a inspeção:

```bash
python3 tools/enviar_comando.py --dados dados --bomba 100 --aquecedor 50
python3 tools/inspecionar.py --dados dados
```

Confirme `ultimo_comando` e as novas atuações. Sem comandos novos, a atuação
expira após 5 ciclos. Não execute o comissionador e o controlador automático
simultaneamente: o arquivo de comando deve ter um único escritor. A planta pode
ser encerrada com Ctrl+C. Cada reinício gera outra sessão e invalida comandos antigos.

**O que observar:** a ferramenta informa o id enviado. Depois, `Comando confirmado`
mostra esse id e o nível passa a subir enquanto a bomba está atuando. Se esperar
sem enviar um id novo, a planta zera os atuadores após cinco ciclos. Isso ajuda a
distinguir pedido escrito, pedido aceito e atuação expirada.

## 4. Abrir o esqueleto Streamlit

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
make supervisor PYTHON=.venv/bin/python
```

A página inicial tem título, diretório e aviso de implementação incompleta.
A equipe desenvolverá a leitura de `telemetria.json`, sem acesso direto à planta.
A variável `POO_DADOS` pode escolher outro diretório para testes e demonstração.
`requirements-dev.txt` instala também as ferramentas de cobertura; a planta
isolada usa apenas a biblioteca padrão. Ao terminar de observar a página,
encerre o comando de Streamlit com Ctrl+C no terminal onde o iniciou.

## 5. Incrementos e testes cumulativos

Integre cada PR antes de abrir a branch seguinte. Parta da main atualizada e
altere `ETAPA_ATUAL` no mesmo incremento, para que a CI da main mantenha as verificações.
`make test` sem `ETAPA` lê esse arquivo; especificar `ETAPA=01`, por exemplo,
permite testar a próxima etapa antes de integrá-la.

| Branch | `ETAPA_ATUAL` | Comando local e da CI | Comportamento verificado |
|---|---|---|---|
| `projeto/00-ambiente` | `00` | `make test ETAPA=00` | planta e build inicial |
| `projeto/01-aquisicao` | `01` | `make test ETAPA=01` | anteriores + aquisição, falhas e testes autorais C++ |
| `projeto/02-controle` | `02` | `make test ETAPA=02` | anteriores + comando e confirmação da planta |
| `projeto/03-supervisor` | `03` | `make test ETAPA=03` | anteriores + tela e testes autorais Python |
| `projeto/04-entrega` | `03` | `make test ETAPA=03` | regressão completa e casos autorais |

Na etapa 03, instale `requirements-dev.txt` e use
`make test ETAPA=03 PYTHON=.venv/bin/python`; o ambiente ativo da CI já tem as
dependências. `AppTest` verifica a tela sem iniciar servidor nem navegador.

As etapas 01–03 falham inicialmente porque o aluno ainda não implementou os
comportamentos. A mensagem `Falta telemetria.json` orienta a primeira aquisição.
O controlador deve aceitar `--dados DIRETORIO --uma-vez`; `--uma-vez` processa uma
aquisição e encerra. A equipe também implementa o laço contínuo para a demonstração.

Fluxo de uma etapa, após integrar a anterior:

```bash
git switch main
git pull --ff-only origin main
git switch -c projeto/01-aquisicao
make test ETAPA=01
```

Depois de implementar, atualizar `ETAPA_ATUAL` e validar, faça commits pequenos,
push para `origin` e abra a PR. A PR inclui saída local, link da CI do commit,
explicação técnica, UML quando mudar e registro do uso de IA.

## 6. Testes que a equipe acrescenta

Cada objeto que você criar precisa de testes que mostrem seu comportamento.
Os contratos fornecidos não substituem os testes das suas classes e políticas.
Para cada responsabilidade, escolha um caso comum, uma fronteira e uma falha
quando aplicáveis. Verifique resultado e estado preservado; não apenas que o código executa.

| Código da equipe | Onde escrever os testes | Como serão executados |
|---|---|---|
| classes C++ em `controlador/` | `tests/cpp/autorais_*.cpp`, com um `main` por arquivo | o Makefile compila e o runner executa os binários |
| objetos Python do supervisor/persistência | `tests/autorais_*.py`, usando `unittest` | o runner descobre e executa os casos |

O Makefile encontra arquivos `.cpp` dentro de `controlador/` e liga os objetos
de implementação aos testes, sem incluir o `main.cpp` do aplicativo. Classes
definidas em `.hpp` também podem ser incluídas pelos testes. Separe a lógica de
domínio da função `main`, para testá-la sem iniciar o programa completo.

Desde a etapa 01, o comando exige ao menos um executável de teste autoral C++;
na etapa 03, exige também casos autorais Python. Essa checagem confirma registro
e execução, sem provar que todas as classes foram cobertas. A matriz de testes
e a revisão do código complementam a automação.

Comece pelo [guia de testes de objetos](docs/TESTES.md), com exemplos completos,
saídas esperadas e um exercício de provocar e corrigir uma falha. Depois rode:

```bash
make test ETAPA=03 PYTHON=.venv/bin/python
make cobertura ETAPA=03 PYTHON=.venv/bin/python
```

Na primeira linha, procure os nomes dos seus testes, além dos testes fornecidos.
A segunda recompila C++ com instrumentação, repete os mesmos testes e produz:

- `build/relatorios/cpp/index.html`: linhas e ramificações do controlador C++;
- `build/relatorios/python/index.html`: linhas e ramificações do Python;
- `build/relatorios/LEIA-ME.md`: etapa e resultado da execução medida.

Abra os HTMLs localmente no navegador. Localize suas classes e métodos e encontre
os caminhos não executados. No relatório Python, separe a planta pronta dos
objetos escritos pela equipe: o percentual total da planta não demonstra que
o seu código foi testado. Na base inicial, C++ pode aparecer com 0% e Streamlit
com 0%, pois esses comportamentos ainda não foram implementados nem exercitados.

Na demonstração, rode `make test`, mostre seus casos passando e explique uma
lacuna do relatório e como investigá-la. Uma condição pode executar e produzir
resultado errado; por isso cobertura alta precisa acompanhar verificações de
resultado. Não há percentual mínimo arbitrário nem promessa de qualidade por
uma métrica isolada. A CI também gera os relatórios, disponíveis como artefato
`cobertura` da execução correspondente ao commit.

Mantenha no README da sua entrega uma matriz com **objeto/método, comportamento,
teste, caso comum/fronteira/falha e lacuna conhecida**. Preserve as regressões
anteriores ao acrescentar os casos da nova etapa.

Os testes fornecidos verificam contratos observáveis e integração básica. Eles
não provam a correção do controle, a aplicação de padrões, a qualidade da UML,
a persistência nem o entendimento da equipe. Essas evidências dependem dos
testes autorais, da inspeção do diff e da defesa. Workflows e testes são visíveis
e editáveis no fork; CI verde não substitui a revisão técnica.

## 7. Padrões e organização

O controlador concentra as decisões de controle; serialização, arquivos e tela
ficam em fronteiras próprias. Justifique os padrões a partir do problema.

| Técnica/Padrão | Melhor uso | Esforço | Entregável | Limitação |
|---|---|---|---|---|
| Strategy | trocar a política mantendo a aquisição | médio | interface e políticas testadas | exige justificar as variações |
| Command | representar atuações e seus ids | médio | solicitação verificável | não garante aplicação pela planta |
| Repository | separar histórico e apresentação | médio | persistência testável | exige contrato de consulta |
| Observer | notificar mudanças e alarmes | médio | notificações desacopladas | pode duplicar eventos se mal usado |

Comece com Strategy quando variar a política; use Command se a solicitação de
atuação precisar de identidade e rastreio. Para histórico, considere Repository.
O esqueleto não determina sua hierarquia de classes.

## 8. Diagnóstico

- Arquivo ausente: execute a planta e confirme o diretório de trabalho.
- Comando rejeitado: confira sessão, id, chaves e percentuais no contrato.
- Atuadores voltam a zero: a validade é contada em ciclos; gere comandos novos
  somente após novas aquisições e respeite o intervalo da planta.
- Dados repetidos: sessão/ciclo identificam o snapshot; não duplique o histórico.
- Biblioteca JSON C++ ausente: documente sua escolha e instalação no README e CI.

Consulte [o contrato completo](docs/CONTRATO.md) antes de alterar a comunicação.
