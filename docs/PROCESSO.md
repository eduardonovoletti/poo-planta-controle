# Processo de desenvolvimento — passo a passo

Este documento conta **como** o projeto vem sendo feito: de onde veio o código, como
a dupla organiza o repositório, qual é a rotina de cada etapa e o que já foi entregue
em cada uma. Ele complementa os outros documentos sem repetir o conteúdo deles:

| Documento | Responde a |
|---|---|
| [CENARIO.md](CENARIO.md) | **o que** o controlador deve fazer (alvos, políticas, alarmes, prazos) |
| [ARQUITETURA.md](ARQUITETURA.md) | **com quais classes** (responsabilidades, UML, padrões) |
| [CONTRATO.md](CONTRATO.md) | **como os processos conversam** (formato dos arquivos JSON) |
| [TESTES.md](TESTES.md) | **como escrever** testes autorais |
| [PASSAGEM_ETAPA_02.md](PASSAGEM_ETAPA_02.md) | o que falta para fechar a etapa 02 |
| **PROCESSO.md** (este) | **como o trabalho é feito** e em que ponto está |

Situação em 07/12/2026: etapas 00, 01 e 02 integradas na `main` (a 02 pela PR #3); etapa 03 implementada na branch `projeto/03-supervisor`, criada a partir da 02, na PR da etapa 03.

---

## 1. O que é o projeto

Trabalho da disciplina de Programação Orientada a Objetos. São três processos
independentes que conversam **apenas por arquivos JSON** na pasta `dados/`:

```text
Planta (Python, pronta) -> planta.json -> Controlador (C++, da dupla) -> telemetria.json -> Supervisório (Streamlit, da dupla)
     ^                                          |
     +------------- comando_planta.json --------+
```

| Processo | Linguagem | Quem faz | Papel |
|---|---|---|---|
| `planta/` | Python | professor (pronto) | simula um tanque: nível `LT-01` e temperatura `TT-01`; aplica bomba e aquecedor |
| `controlador/` | C++17 | dupla | lê a aquisição, valida, decide a atuação (política), emite comando e publica telemetria |
| `supervisor/` | Python + Streamlit | dupla | mostra a telemetria e os alarmes ao operador; nunca lê a planta diretamente |

Cada arquivo tem **um único escritor**: a planta grava `planta.json`, o controlador grava
`comando_planta.json`, `telemetria.json` e o seu estado. O supervisório só lê.

---

## 2. De onde vem o repositório

1. **Base do professor.** O professor Rafael Emerick publicou o starter em
   `rafaelrezo/poo-planta-controle`. Os três primeiros commits (21/10/2026) são dele
   e devem ser preservados: eles marcam o que foi fornecido.
2. **Fork de entrega da dupla.** O Eduardo fez o fork em
   `eduardonovoletti/poo-planta-controle`. **Este é o repositório de entrega.**
3. **Segundo integrante.** Entra como colaborador do fork do Eduardo, clona esse fork
   e trabalha nas mesmas branches. A autoria fica registrada no autor de cada commit.

Regras herdadas do enunciado:

- O clone tem **somente** o remote `origin`, apontando para o fork de entrega.
  Não se adiciona `upstream` (o `gh` cria um automaticamente; ele foi removido).
- Toda PR vai para a `main` **do próprio fork**, nunca para o repositório do professor.
- Conferência: `git remote -v` deve mostrar só
  `origin https://github.com/eduardonovoletti/poo-planta-controle`.

---

## 3. Preparar o ambiente (feito uma vez por máquina)

O `Makefile` usa ferramentas POSIX (`find`, `mkdir -p`, `g++`), então no Windows tudo
roda dentro do **WSL (Ubuntu)**. No PowerShell/Git Bash, `make` e `g++` não existem e
`python3` pode abrir a Microsoft Store.

```bash
# dentro do Ubuntu (WSL)
sudo apt update
sudo apt install -y build-essential make g++ lcov gcovr python3-venv python3-pip

git clone https://github.com/eduardonovoletti/poo-planta-controle.git
cd poo-planta-controle

# ambiente Python para o supervisório e a cobertura
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt

make test        # usa a etapa escrita em ETAPA_ATUAL
```

Um clone feito pelo Windows (por exemplo em `C:\Users\<voce>\poo-planta-controle`)
também funciona: no WSL ele aparece em `/mnt/c/Users/<voce>/poo-planta-controle`.

A biblioteca de JSON do C++ (**nlohmann/json 3.11.3**) já está copiada em
`controlador/vendor/nlohmann/` com a licença MIT. Ela não precisa ser instalada, nem
na máquina nem na CI.

---

## 4. Como o trabalho é dividido: etapas, branches e testes cumulativos

O enunciado divide o projeto em **etapas**. Cada etapa tem uma branch com nome fixo,
e os testes do professor são **cumulativos**: a etapa N roda os testes de todas as
anteriores mais os seus.

| Etapa | Branch | `ETAPA_ATUAL` | O que os testes passam a cobrar |
|---|---|---|---|
| 00 | `projeto/00-ambiente` | `00` | planta e compilação inicial |
| 01 | `projeto/01-aquisicao` | `01` | + aquisição, falhas e ao menos um teste autoral C++ |
| 02 | `projeto/02-controle` | `02` | + comando emitido e confirmado pela planta |
| 03 | `projeto/03-supervisor` | `03` | + tela Streamlit e testes autorais Python |
| 04 | `projeto/04-entrega` | `03` | regressão completa, README final |

Três mecanismos amarram isso:

- **`ETAPA_ATUAL`**: arquivo de uma linha na raiz. `make test` sem argumento roda a
  etapa escrita nele. Ele muda **na própria branch da etapa**, no mesmo incremento,
  para que a `main` continue verificando tudo depois do merge.
- **CI (GitHub Actions, `.github/workflows/testes.yml`)**: escolhe a etapa **pelo nome
  da branch**. Uma branch com outro nome falha com `Branch sem etapa prevista`.
  Por isso não se criam branches com nomes livres.
- **Testes autorais**: a partir da etapa 01, `make test` exige ao menos um executável
  `tests/cpp/autorais_*.cpp`; na 03, também casos `tests/autorais_*.py`.

---

## 5. Rotina de cada etapa (o passo a passo que vem sendo seguido)

Os passos abaixo foram aplicados nas etapas 00 e 01 e são os mesmos para as próximas.

### Passo 1 — Partir da `main` atualizada

```bash
git switch main
git pull --ff-only origin main
git switch -c projeto/NN-nome      # ou: git switch projeto/NN-nome, se já existir no GitHub
```

A etapa seguinte só começa depois que a PR da anterior foi integrada.
Exceção registrada: a etapa 03 começou com a PR da 02 ainda em revisão, a partir da branch
`projeto/02-controle`. A PR da 03 só deve ser aberta (ou integrada) depois do merge da 02;
até lá, o diff dela mostra também os commits da 02.

### Passo 2 — Ver o que falta pelos testes

```bash
make test ETAPA=NN
```

Os testes do professor da nova etapa **falham** no início. Essa falha é a lista do que
falta. Exemplo real: na etapa 02, `make test ETAPA=02` falha exatamente em
`test_comando_aplicado_no_proximo_ciclo` e `test_mesmo_ciclo_nao_gera_novo_comando`.

### Passo 3 — Decidir antes de codificar

As decisões de engenharia (alvos, limites, políticas, padrões de projeto) vão primeiro
para `docs/CENARIO.md` e `docs/ARQUITETURA.md`, com a justificativa. Os números são
conferidos contra o modelo da planta. Por exemplo, a temperatura máxima alcançável é
57,5 °C, então nenhum alvo ou alarme pode ficar acima dela.

### Passo 4 — Uma classe por vez, sempre com o seu teste

Para cada classe:

1. Criar `controlador/<nome>.hpp` e `controlador/<nome>.cpp`. Toda lógica fica **fora** do
   `main.cpp`, porque o Makefile não liga `main.o` aos testes autorais.
2. Validar a invariante no construtor. Objetos de valor (`Medicao`, `Atuacao`) são imutáveis.
3. Criar `tests/cpp/autorais_<nome>.cpp`, com um `main` que retorna 0 ou 1 e as funções
   `verificar` / `verificarRecusa`. O modelo é `tests/cpp/autorais_medicao.cpp`.
4. Cobrir, para cada responsabilidade, **um caso comum, uma fronteira e uma falha**,
   conferindo valores e não apenas "não travou". Usar pastas temporárias e valores
   escolhidos, nunca sorteios.

### Passo 5 — Provar que o teste detecta erro

Depois que o teste passa, **quebra-se o código de propósito**. Por exemplo, trocar `>`
por `>=`, `is_number_integer()` por `is_number()` ou `rename` por cópia. Em seguida
confirma-se que o teste falha e volta a passar quando o código é restaurado. Cada uma
dessas provas fica anotada na coluna "validação" do `AI_LOG.md`.

### Passo 6 — Commit pequeno

Um commit por incremento coerente (classe + teste), com mensagem em primeira pessoa no
passado: "Criei…", "Adicionei…", "Corrigi…", "Liguei…". O autor do commit é o integrante
que fez o trabalho.

### Passo 7 — Registrar o uso de IA

Toda ajuda de IA vira uma linha no [AI_LOG.md](../AI_LOG.md), com estes campos:
**data e ferramenta**, **pedido**, **o que foi aceito**, **o que foi rejeitado** e a
**justificativa técnica e a validação**. As sugestões rejeitadas também são registradas.
Exemplos: o alarme `TEMP_BAIXA` foi retirado, o Observer foi preterido e os campos extras
deixaram de ser ignorados. Se não houve uso de IA, isso também é registrado.

### Passo 8 — Atualizar a documentação

- `docs/ARQUITETURA.md`: tabela de classes, coluna **Etapa** e diagrama UML (Mermaid).
- `README.md`: uma linha nova na **matriz de testes autorais** para cada comportamento testado.
- `ETAPA_ATUAL`: passa para o número da etapa.

### Passo 9 — Validar do zero

```bash
make test ETAPA=NN
make cobertura ETAPA=NN PYTHON=.venv/bin/python   # relatório em build/relatorios/
```

A pasta `vendor/` fica fora da cobertura.

### Passo 10 — PR, revisão cruzada e merge

```bash
git push -u origin projeto/NN-nome
```

Abrir a PR para a `main` **do fork de entrega**, preenchendo
`.github/pull_request_template.md`: o incremento, as evidências (comando, CI, casos
testados, cobertura), a revisão cruzada e a IA. A CI tem que estar verde. O outro
integrante **revisa** a PR antes do merge. Depois do merge, volta-se ao Passo 1.

---

## 6. Linha do tempo: o que foi feito em cada etapa

### Base do professor — 21/10/2026

| Commit | Conteúdo |
|---|---|
| `491d113` | planta JSON pronta, esqueletos do controlador e do supervisório |
| `bba19ae` | actions da CI fixadas por commit |
| `35b102b` | guia de primeiro uso; testes autorais com cobertura |

### Etapa 00 — ambiente, cenário e arquitetura (03/12/2026, PR #1)

1. Ambiente WSL preparado (make, g++, lcov, gcovr, venv); fork clonado; remote `upstream`
   removido; `make test ETAPA=00` com 12 testes OK.
2. Leitura do contrato. Ficou decidido que uma aquisição é identificada por
   **sessão + ciclo**, e não pelo timestamp, porque vários ciclos podem cair no mesmo segundo.
3. `0a3b73f` — `docs/CENARIO.md`: alvos de **60 % de nível** e **40 °C**, faixas de
   operação, políticas liga-desliga e proporcional, prazos. Os parâmetros foram conferidos
   pelas contas do modelo: bomba de equilíbrio 33,3 %, aquecedor de equilíbrio 53,3 %,
   temperatura máxima 57,5 °C.
4. `014d8c9` — alarmes com **limites inclusivos** (`NIVEL_BAIXO ≤ 20`, `NIVEL_ALTO ≥ 90`,
   `TEMP_ALTA ≥ 50`). O `TEMP_BAIXA` saiu porque dispararia em toda partida (fadiga de alarmes).
5. `9a3eb94` — `docs/ARQUITETURA.md` com as classes e o UML. Os padrões escolhidos foram
   **Strategy** (políticas), **Command** (comandos) e **Repository** (estado). O
   **Observer** para alarmes ficou registrado como alternativa descartada.
6. `bea247f` — registro de IA da etapa. Merge `82ed60a`.

### Etapa 01 — aquisição e telemetria em C++ (03 a 06/12/2026, PR #2)

| Commit | O que entrou | Ponto de atenção |
|---|---|---|
| `5a4ba7f` | nlohmann/json 3.11.3 em `controlador/vendor/` | o contrato proíbe tratar JSON com regex; copiar a biblioteca evita instalação na CI |
| `b261504` | `Medicao`: imutável, valida tag, tipo, unidade, status e valor finito em 0–100 | sem `atualizar()`: uma medição é o fato de um ciclo |
| `d1579b4` | `Atuacao` e `Aquisicao` | identidade por sessão **e** ciclo (após reinício o ciclo recomeça); `Aquisicao` não conhece JSON |
| `1706f59` | `LeitorAquisicao` e `ArquivoJson::ler` | tipos JSON estritos (`"3"`, `3.0`, `true` não são inteiros); campos extras recusados |
| `12882ec` | `ArquivoJson::gravarAtomico` e `Telemetria` | temporário na mesma pasta + `rename`; sem `fsync` (limitação registrada) |
| `da32223` | `Controlador::processarCiclo()`, `OpcoesCli`, `main.cpp` | retornos `0` ok, `1` aquisição inválida, `2` argumentos inválidos; diagnósticos em `stderr`; modo contínuo |
| `a86bce9` | `ETAPA_ATUAL` = `01` | — |
| `1b2ca4d` | ARQUITETURA e UML atualizados | — |
| `b926651` | AI_LOG da etapa 01 | — |

Merge `7071943`. Resultado: `make test ETAPA=01` com **15 testes do professor e 8
executáveis autorais C++**, todos passando.

### Etapa 02 — controle (06/12/2026)

Revisão e preparação, por Eduardo:

| Commit | Conteúdo |
|---|---|
| `b520d21` | correção do CENARIO: os diagnósticos `AQUISICAO_INDISPONIVEL` e `AQUISICAO_OBSOLETA` passam para o **supervisório**, porque, pelo contrato, o controlador não grava telemetria quando a entrada é inválida |
| `eaae9c5` | matriz de testes autorais no README (39 linhas, cobrindo as classes da etapa 01) |
| `b6dd558` | guia [PASSAGEM_ETAPA_02.md](PASSAGEM_ETAPA_02.md) |
| `03be7ca` | AI_LOG da revisão |

Implementação, por Fabio:

| Commit | O que entrou | Ponto de atenção |
|---|---|---|
| `4e6a952`, `1c1e531` | este documento de processo | — |
| `3f3f07c` | decisão: aquisição com mais de 3 s publica telemetria mas **não emite comando** (CENARIO 6.2) | sem comando novo, a planta vai sozinha ao estado seguro em 5 ciclos |
| `49c1096` | `Alarme`, `RegraLimite`, `AvaliadorAlarmes`; alarmes publicados na telemetria | limites inclusivos testados em 19,9 / 20,0 / 20,1 |
| `4b16dba` | **Strategy**: `PoliticaControle`, `PoliticaLigaDesliga`, `PoliticaProporcional` | nível 58 % com a bomba ligada: 100 % × 53,3 % |
| `04c8f7c` | **Command**: `ComandoAtuacao`, `GerenciadorComandos` | próximo id = `max(id salvo, ultimo_comando) + 1`; um comando por aquisição |
| `4f8f9ca` | **Repository**: `RepositorioEstado` em `controlador_estado.json` | arquivo inválido volta ao estado inicial com aviso, sem derrubar o controlador |
| `066935b` | tudo ligado no `Controlador`; opção `--politica` | estado relido a cada ciclo e salvo só no fim |
| `ab8a341`, `c927928`, `7c686fe` | `ETAPA_ATUAL` = `02`, ARQUITETURA e UML, matriz, AI_LOG | — |
| `ba47696` | **expiração de comando**: prazo de 5 ciclos pendente e aviso `comando_expirado` da planta | revisão contra o enunciado (seção 8 pede testes de expiração) |
| `8d45eb5` | `comando_solicitado` na telemetria, para o supervisório mostrar a confirmação | extensão do contrato em campo separado de `atuadores` (requisitos 5 e 8) |
| (seguintes) | matriz com os números de requisito do enunciado, documentos e AI_LOG | — |

### Etapa 03 — supervisório (07/12/2026)

Implementação, por Fabio, na branch `projeto/03-supervisor` (criada a partir da 02):

| Commit | O que entrou | Ponto de atenção |
|---|---|---|
| `6bc67cf` | `LeitorTelemetria` e os objetos de valor da telemetria; `Telemetria.confirmacao()` | validação estrita como no C++; `comando_solicitado` é opcional porque o teste fornecido não o tem |
| `f42c267` | `MonitorAquisicao`: `AQUISICAO_OBSOLETA` (> 3 s) e `AQUISICAO_INDISPONIVEL` | os dois diagnósticos que o CENARIO (6.1) deixou para o supervisório |
| `a489aca` | **Repository**: `RepositorioHistorico` em SQLite e `exportar_csv` | chave primária (sessão, ciclo) + `INSERT OR IGNORE`: atualizar a tela não duplica |
| `6ecab7a` | tela Streamlit (`app.py`), testes da tela com `AppTest` e o caminho completo planta → controlador → tela | a tela só coordena; a parte dinâmica é um `st.fragment` atualizado a cada 1 s |
| `a099103` | `ETAPA_ATUAL` = `03` | — |
| `122262d` | ARQUITETURA (seção 8, com UML), README (como rodar e matriz) e este documento | — |
| `149e871` | testes dos caminhos de falha apontados pela cobertura; propriedade sem uso removida | `app.py` 98 %, `diagnostico.py` e `historico.py` 100 %, `telemetria.py` 99 % |
| `88a46ea` | AI_LOG da etapa 03 | — |
| `46ca105` | o apoio dos testes da tela aplica `POO_DADOS` em toda execução | antes, reexecutar a tela lia a pasta `dados/` da raiz, e o teste de não duplicar passava sem olhar a pasta do teste |
| `22c04e2` | o histórico acompanha a sessão nova quando a planta reinicia | achado na conferência no navegador; a chave do seletor inclui a sessão atual |
| `e0d7470` | gráficos em Vega-Lite escrito em dicionário no lugar do `st.line_chart` | cada atualização do painel caiu de 0,8 s para 0,06 s, com o intervalo de 1 s |
| (seguintes) | README, ARQUITETURA, este documento e AI_LOG com a conferência no navegador e com a situação depois do merge da PR #3 | — |

---

## 7. Estado atual (07/12/2026)

| Verificação | Resultado |
|---|---|
| `make test ETAPA=02` | **PASSOU** — 17 testes do professor, 12 executáveis autorais C++ |
| `make test ETAPA=03` (branch `projeto/03-supervisor`) | **PASSOU** — 19 testes do professor, 12 executáveis autorais C++ e 49 casos autorais Python |
| planta real + controlador contínuo + tela (14 ciclos, proporcional) | sem exceção na tela; 1 linha por sessão/ciclo no histórico; `AQUISICAO_OBSOLETA` depois que a planta parou; servidor Streamlit responde em `/_stcore/health` |
| tela no navegador: `make supervisor`, controlador contínuo e planta real (15 ciclos, 10 s parada, sessão nova com 35 ciclos), página no Edge sem janela lida a cada 1 s pelo protocolo de depuração | a página não recarregou; ciclo e histórico subiram 1 por segundo; `AQUISICAO_OBSOLETA` com 4,7 s depois da parada, e a idade cresceu 1 s por segundo; a sessão nova apareceu no histórico já na primeira atualização (1 de 1); a sessão antiga, escolhida à mão, continuou selecionada por 10 s enquanto o topo seguia a nova; banco com 15 e 34 linhas, uma por ciclo; log do servidor sem erro |
| tempo de uma atualização do painel (cProfile, 120 ciclos no histórico) | 0,06 s (0,8 s com o `st.line_chart`) |
| planta real + controlador contínuo (25 ciclos, as duas políticas) | todos os comandos aceitos (`ultimo_comando` = id, `erro_comando` nulo); proporcional estabiliza em 60 % e 39,8 °C |
| `ETAPA_ATUAL` na branch `projeto/02-controle` | `02` |
| `ETAPA_ATUAL` na branch `projeto/03-supervisor` | `03` |
| `ETAPA_ATUAL` na `main` | `03` (PR #4 integrada em 07/12/2026, commit `d3c5f63`) |

### Pendências de processo

- Feito em 07/12/2026: revisão do Eduardo registrada na PR #3 (comentário, porque ela já estava
  integrada) e aprovação da PR #4 antes do merge (`d3c5f63`).
- Feito em 07/12/2026: nomes e usuários GitHub da dupla no README (seção 9).
- Feito em 08/12/2026: revisão do Fabio nas PRs #1 (etapa 00), #2 (etapa 01) e #5 (etapa 04),
  como comentário, porque as três já estavam integradas (seção 9).

---

## 8. Etapa 04 — entrega (07/12/2026, branch `projeto/04-entrega`)

- README final no topo: cenário, dependências (C++ incluído), como executar os três processos,
  parâmetros, contratos e recuperação, estratégias e padrões, testes, persistência, divisão de
  trabalho, limitações e o fork de entrega.
- `docs/DEMONSTRACAO.md`: roteiro de 10–12 minutos que cobre todos os itens da seção 10 do
  enunciado, com as falhas provocadas pelos terminais.
- Roteiro ensaiado numa pasta temporária: controlador avisando antes da planta existir, comando
  confirmado no ciclo seguinte, expiração com o controlador parado, `NIVEL_ALTO` e descida do
  nível com o proporcional na volta.
- `ETAPA_ATUAL` continua `03`: a etapa 04 não traz requisito novo; a suíte cumulativa tem que
  continuar passando. `make test ETAPA=03`: 68 testes, 12 executáveis C++ e 49 casos Python, OK.
  `make cobertura ETAPA=03`: C++ 95,4 % das linhas, 99,2 % das funções e 52,0 % dos ramos;
  Python autoral 98 % (números corrigidos na seção 9).
- Ajustes de exibição pedidos pelo Eduardo depois de ver a tela rodando: tema escuro com
  laranja, layout largo e o título "Supervisório Planta POO"; **hora local de Brasília**,
  porque ele queria ver na tela o horário do relógio dele (o contrato continua em UTC); e a
  confirmação do comando anterior na tela e no histórico, porque todos os comandos apareciam
  como "pendente". Detalhes na ARQUITETURA, seção 8.6.1. Com os 7 testes novos,
  `make test ETAPA=03` passa com 75 testes, 12 executáveis C++ e 56 casos Python.

---

## 9. Revisão e ajustes finais (08/12/2026, branch `projeto/04-entrega`)

- **Revisão cruzada das etapas do Eduardo**, pelo Fabio, feita contra o enunciado, com
  `make test ETAPA=03` e `make cobertura ETAPA=03` numa cópia limpa da `main`. Como as três PRs
  já estavam integradas, a revisão foi publicada como comentário, no mesmo formato da revisão do
  Eduardo na #3: [PR #1](https://github.com/eduardonovoletti/poo-planta-controle/pull/1#issuecomment-7524304023),
  [PR #2](https://github.com/eduardonovoletti/poo-planta-controle/pull/2#issuecomment-7524304896) e
  [PR #5](https://github.com/eduardonovoletti/poo-planta-controle/pull/5#issuecomment-7524305802).
  A revisão da #5 apontou os ajustes abaixo, que não bloqueavam a entrega.
- **Divisão de trabalho completa no README (seção 9):** a passagem da etapa 02 e os ajustes da
  tela, do Eduardo; a revisão das PRs #1, #2 e #5, estes ajustes e o relatório, do Fabio.
- **Cobertura corrigida no README (seção 7)**, medida em 08/12/2026 no commit `c26422b`. A CI
  mede os mesmos números:
  - C++: 95,2 % das linhas (654 de 687), e não 95,4 %; 99,2 % das funções; 52,0 % dos ramos.
  - Python: os 98 % da seção 8 eram a linha TOTAL do coverage.py, que soma a planta do
    professor (`planta/simulador.py`, com 30 dos 134 ramos). Só o `supervisor/` tem 427 de 429
    linhas e 101 de 104 ramos, ou 99 % juntando os dois.
- **Exceção do comissionador (README, seção 5):** o `tools/enviar_comando.py` grava o
  `comando_planta.json` no passo 3 do roteiro, só com o controlador parado. O roteiro já dizia
  isso, e agora o README também explica essa exceção à tabela de escritor único.
- **AI_LOG, linha 46:** as barras invertidas viraram crases.
- **Relatório final** em `docs/RELATORIO.pdf`: artigo de 9 páginas nas normas da ABNT, com sumário
  e seções numeradas, impresso pelo Chrome sem janela a partir de um HTML que fica fora do
  repositório. A primeira versão, de 7 páginas, entrou com a PR #6 junto com o HTML que a gerava
  (`docs/RELATORIO.html`). A PR seguinte trocou o PDF pela versão final e removeu esse HTML.
- **Validação:** nenhum código, teste ou contrato mudou, e o `ETAPA_ATUAL` continua `03`.
  `make test ETAPA=03` passou com 75 testes, 12 executáveis C++ e 56 casos Python.
