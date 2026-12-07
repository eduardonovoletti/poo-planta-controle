# Passagem para a etapa 02 — políticas, comandos e alarmes

Documento para o integrante que vai implementar a etapa 02. Resume o que existe,
o que falta e as convenções já usadas, para continuar sem reabrir decisões tomadas.

> **Situação (06/12/2026): implementada** na branch `projeto/02-controle`. As decisões em aberto
> da seção 4.3 foram tomadas e registradas em [CENARIO.md](CENARIO.md) (seção 6.2) e em
> [ARQUITETURA.md](ARQUITETURA.md) (seção 6.1). Este guia fica como registro da passagem.

## 1. Como a dupla junta as contribuições

- **Fork de entrega:** `eduardonovoletti/poo-planta-controle`. Todas as PRs vão para a
  `main` deste fork, nunca para o repositório do professor.
- O segundo integrante entra como **colaborador** do fork de entrega e trabalha nas branches
  `projeto/NN-...` dele. A autoria fica registrada nos commits de cada um.
- Cada integrante **revisa** as PRs do outro (comentário ou aprovação no GitHub).
- Pendente: revisão das PRs #1 (etapa 00) e #2 (etapa 01) pelo segundo integrante.

## 2. Preparar o ambiente (Linux ou WSL Ubuntu)

```bash
sudo apt install -y build-essential make g++ lcov gcovr python3-venv python3-pip
git clone https://github.com/eduardonovoletti/poo-planta-controle.git
cd poo-planta-controle
git switch projeto/02-controle
make test ETAPA=01          # deve passar: 15 testes do professor + 8 autorais C++
make test ETAPA=02          # deve falhar só em 2 testes de comando (é o trabalho desta etapa)
```

A biblioteca de JSON (nlohmann/json 3.11.3) já está em `controlador/vendor/` e não precisa
ser instalada. Para a cobertura: `python3 -m venv .venv`,
`.venv/bin/python -m pip install -r requirements-dev.txt` e
`make cobertura ETAPA=02 PYTHON=.venv/bin/python`.

## 3. O que já existe (etapa 01)

Leia primeiro `controlador/controlador.cpp` e `controlador/main.cpp`: são curtos e mostram o fluxo.

| Classe | Arquivo | Uso na etapa 02 |
|---|---|---|
| `Aquisicao` | `aquisicao.hpp` | entrada das políticas; `medicao("nivel")`, `medicao("temperatura")`, `ultimoComando()`, `sessao()`, `ciclo()`, `mesmaIdentidade()` |
| `Atuacao` | `atuacao.hpp` | saída das políticas e conteúdo do comando; recusa valores fora de 0–100 (a política precisa limitar antes de criar) |
| `LeitorAquisicao` | `leitor_aquisicao.hpp` | já lê e valida `planta.json`; erros viram `ErroAquisicao` |
| `ArquivoJson` | `arquivo_json.hpp` | use `gravarAtomico` para `comando_planta.json` e `controlador_estado.json` |
| `Telemetria` | `telemetria.hpp` | hoje publica `alarmes: []`; deve receber a lista do `AvaliadorAlarmes` |
| `Controlador` | `controlador.hpp` | ponto onde entram política, comandos, alarmes e repositório |
| `OpcoesCli` | `opcoes_cli.hpp` | acrescentar `--politica liga-desliga|proporcional` |

Retornos do programa: `0` ok, `1` aquisição/arquivo inválido, `2` argumentos inválidos.

## 4. O que a etapa 02 precisa entregar

### 4.1. O que os testes do professor cobram (`tests/test_controlador.py`, classe `TestAtuacao`)

1. `test_comando_aplicado_no_proximo_ciclo`: após `controlador --dados DIR --uma-vez`, existe
   `comando_planta.json` com `sessao` igual à da aquisição, `id` inteiro maior que
   `ultimo_comando` e `atuadores` com exatamente `bomba` e `aquecedor` em 0–100. A planta
   precisa aceitar esse comando no ciclo seguinte (`erro_comando` null e `ultimo_comando == id`).
2. `test_mesmo_ciclo_nao_gera_novo_comando`: rodar `--uma-vez` duas vezes sobre o mesmo
   `planta.json` deixa `comando_planta.json` **idêntico**. Como cada `--uma-vez` é um processo novo,
   a última sessão/ciclo processada e o último id precisam ficar em
   `dados/controlador_estado.json` (`RepositorioEstado`).

### 4.2. O que o enunciado cobra (seção 4) e já está planejado em `docs/ARQUITETURA.md`

- **Strategy:** interface `PoliticaControle` com `PoliticaLigaDesliga` (histerese, guarda a última
  decisão) e `PoliticaProporcional` (base + Kp × erro, limitada a 0–100). Parâmetros e exemplos
  numéricos em `docs/CENARIO.md`, seção 5. Teste obrigatório: nível 58 % com a bomba ligada →
  liga-desliga mantém 100 %, proporcional pede 53,3 %.
- **Command:** `ComandoAtuacao` (sessão, id, `Atuacao`, situação pendente/confirmado/expirado) e
  `GerenciadorComandos` (próximo id, confirmação por `ultimo_comando`, sessão nova recomeça).
  No máximo um comando novo por aquisição; nunca renovar ao reler o mesmo ciclo.
- **Repository:** `RepositorioEstado` lendo e gravando `controlador_estado.json`. Arquivo de estado
  inválido deve voltar ao estado inicial, sem derrubar o controlador. A memória do liga-desliga
  também precisa ficar nele.
- **Alarmes:** `RegraLimite` + `AvaliadorAlarmes` com `NIVEL_BAIXO` (≤ 20 %), `NIVEL_ALTO` (≥ 90 %)
  e `TEMP_ALTA` (≥ 50 °C), **limites inclusivos** (teste 19,9 / 20,0 / 20,1). Publicados em
  `alarmes` com `codigo`, `mensagem` e `severidade`.
- Opção `--politica` em `OpcoesCli`.
- Atualizar `ETAPA_ATUAL` para `02` nesta branch.

### 4.3. Decisões em aberto (decidam e registrem em `docs/ARQUITETURA.md`)

- Emitir ou não comando quando o `timestamp` do `planta.json` já tem mais de 3 s ao ser lido
  (`docs/CENARIO.md`, seção 6.1).
- Como reconciliar o id ao reiniciar o controlador (contrato, seção 3): partir de
  `max(ultimo id salvo, ultimo_comando da aquisição) + 1` na mesma sessão é uma opção.
- Se a solicitação do controlador também aparece na telemetria: use **outro campo** (por exemplo
  `comando_solicitado`), nunca `atuadores`, que é a atuação observada.

## 5. Convenções já usadas

- Classes em `controlador/<nome>.hpp` + `.cpp`; lógica fora do `main` (o Makefile não liga
  `main.o` aos testes autorais).
- Objetos de valor imutáveis, com a invariante validada no construtor.
- Testes em `tests/cpp/autorais_<nome>.cpp`, com um `main` que retorna 0/1 e as funções
  `verificar` / `verificarRecusa` (veja `tests/cpp/autorais_medicao.cpp`). Para cada
  responsabilidade: um caso comum, uma fronteira e uma falha, conferindo valores, não só
  "não travou". Use pastas temporárias e valores escolhidos, nunca sorteios.
- Depois de escrever um teste, **quebre o código de propósito** e confirme que ele falha.
- Commits pequenos, com mensagem no estilo "Criei…", "Adicionei…", "Corrigi…".
- A cada passo, registre no `AI_LOG.md` (data, ferramenta, pedido, aceito, rejeitado, validação),
  ou registre que não usou IA.
- Ao terminar: atualize a UML e as tabelas em `docs/ARQUITETURA.md`, acrescente as linhas novas na
  matriz do `README.md`, rode `make test ETAPA=02` e `make cobertura ETAPA=02 PYTHON=.venv/bin/python`,
  e abra a PR seguindo `.github/pull_request_template.md`.

## 6. Atenção com a CI

A CI só aceita branches com os nomes previstos (`projeto/00-ambiente` … `projeto/04-entrega`).
Uma branch com outro nome falha com "Branch sem etapa prevista". Enquanto a etapa 02 não estiver
pronta, a CI de `projeto/02-controle` fica vermelha nos 2 testes de comando; isso é esperado.
