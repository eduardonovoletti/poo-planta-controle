# Arquitetura do controlador C++

Este documento descreve o que já está implementado e o que está planejado.
A coluna **Etapa** das tabelas indica quando cada classe entrou ou vai entrar.
O documento é atualizado sempre que o código muda o desenho.
Os parâmetros (alvos, faixas, alarmes e prazos) estão em [CENARIO.md](CENARIO.md).

## 1. Restrições que vêm do contrato e dos testes fornecidos

- CLI: `controlador --dados DIR [--uma-vez] [--intervalo-ms N]` (na etapa 02 entra
  `--politica liga-desliga|proporcional`). `--uma-vez` processa uma aquisição e encerra.
  Sem essa opção, o controlador relê `planta.json` a cada `N` ms (padrão 500) até Ctrl+C.
- Códigos de retorno: `0` ok; `1` aquisição ou arquivo inválido; `2` argumentos inválidos.
  Mensagens normais vão para a saída padrão, e diagnósticos para a saída de erro.
- Entrada inválida (`{`, `null`, `[]`, `{}`, arquivo ausente) faz o programa retornar código
  diferente de 0 e **não sobrescreve** a `telemetria.json` anterior.
- O controlador relê o mesmo par sessão/ciclo sem emitir comando novo. Como cada
  `--uma-vez` é um processo novo, essa memória precisará ficar em arquivo na etapa 02
  (`dados/controlador_estado.json`, escrito apenas pelo controlador).
- O JSON é tratado com a biblioteca nlohmann/json 3.11.3, cabeçalho único em
  `controlador/vendor/nlohmann/` (com a licença MIT), nunca com expressões regulares.
  A pasta `vendor/` fica fora do relatório de cobertura.

## 2. Classes e responsabilidades

| Classe | Responsabilidade | Conceito de POO / padrão | Etapa |
|---|---|---|---|
| `Medicao` | tag, tipo, valor, unidade e status de uma leitura; o construtor recusa valor não finito, fora de 0–100, unidade incompatível, tipo desconhecido, status diferente de `operando` e tag vazia | encapsulamento com invariante; imutável | 01 |
| `Atuacao` | percentuais da bomba e do aquecedor, sempre finitos e em 0–100 | objeto de valor imutável | 01 |
| `Aquisicao` | snapshot de um `planta.json`; valida as regras do conjunto (versão 1, ciclo ≥ 1, exatamente um nível e uma temperatura, timestamp no formato do contrato); identidade por sessão/ciclo | encapsulamento; não conhece JSON | 01 |
| `ArquivoJson` | lê JSON e grava de forma atômica (temporário na mesma pasta + `rename`) | fronteira com o sistema de arquivos | 01 |
| `LeitorAquisicao` | converte `planta.json` em `Aquisicao`: campos exatos do contrato (extras recusados), tipos JSON estritos; transforma qualquer falha em `ErroAquisicao` | fronteira de entrada; encapsula a biblioteca | 01 |
| `Telemetria` | monta `telemetria.json`: copia os 9 campos de origem e acrescenta `alarmes` | serialização de saída | 01 |
| `OpcoesCli` | interpreta os argumentos da linha de comando | — | 01 |
| `Controlador` | coordena um ciclo, sem fazer o trabalho das partes; não republica um ciclo repetido | composição | 01 (cresce na 02) |
| `ErroAquisicao`, `ErroArquivoJson`, `ErroArgumentos` | um tipo de exceção por fronteira, para o `main` decidir o código de retorno | hierarquia de exceções | 01 |
| `main.cpp` | interpreta os argumentos, cria o `Controlador`, imprime mensagens e devolve o código de retorno | — | 01 |
| `PoliticaControle` | interface: `Atuacao decidir(const Aquisicao&)` | **Strategy** (abstração) | 02 |
| `PoliticaLigaDesliga` | histerese: abaixo da faixa 100 %, acima 0 %, dentro mantém a última decisão | Strategy concreta, com estado | 02 |
| `PoliticaProporcional` | base + Kp × (alvo − medição), limitada a 0–100 | Strategy concreta, sem estado | 02 |
| `ComandoAtuacao` | sessão, id, `Atuacao` e situação (pendente, confirmado ou expirado) | **Command** | 02 |
| `GerenciadorComandos` | gera o próximo id, acompanha o comando pendente, confirma por `ultimo_comando` e reinicia ao mudar de sessão | ciclo de vida do Command | 02 |
| `RegraLimite` | uma regra de alarme: código, grandeza, limite, direção (≤ ou ≥) e severidade | regra parametrizada | 02 |
| `AvaliadorAlarmes` | aplica a lista de `RegraLimite` e devolve os `Alarme` ativos | composição | 02 |
| `Alarme` | código, mensagem e severidade | objeto de valor | 02 |
| `RepositorioEstado` | carrega e salva a última sessão/ciclo processada, o último id e a memória da política | **Repository** | 02 |

## 3. Diagrama de classes (UML)

As classes marcadas com `<<etapa 02>>` ainda não existem no código.

```mermaid
classDiagram
    direction LR

    class Controlador {
        -path dados
        -optional~string~ ultimaSessao
        -optional~int64~ ultimoCiclo
        +Controlador(dados)
        +processarCiclo() ResultadoCiclo
        +caminhoPlanta() path
        +caminhoTelemetria() path
    }

    class ResultadoCiclo {
        <<enumeration>>
        Processado
        Repetido
    }

    class OpcoesCli {
        +path dados
        +bool umaVez
        +int intervaloMs
        +bool ajuda
        +interpretar(argumentos)$ OpcoesCli
    }

    class LeitorAquisicao {
        +ler(caminho)$ Aquisicao
        +converter(json)$ Aquisicao
    }

    class ArquivoJson {
        +ler(caminho)$ json
        +gravarAtomico(caminho, json)$
    }

    class Telemetria {
        +montar(Aquisicao)$ json
    }

    class Aquisicao {
        -int versao
        -string sessao
        -int64 ciclo
        -string timestamp
        -vector~Medicao~ medicoes
        -Atuacao atuadores
        -int64 ultimoComando
        -optional~string~ erroComando
        -optional~string~ motivoSeguro
        +mesmaIdentidade(sessao, ciclo) bool
        +medicao(tipo) Medicao
        +instante() time_point
        +converterTimestamp(texto)$ time_point
    }

    class Medicao {
        -string tag
        -string tipo
        -double valor
        -string unidade
        -string status
        +Medicao(tag, tipo, valor, unidade, status)
        +valor() double
        +unidadeEsperada(tipo)$ string
    }

    class Atuacao {
        -double bomba
        -double aquecedor
        +Atuacao(bomba, aquecedor)
    }

    class ErroAquisicao
    class ErroArquivoJson
    class ErroArgumentos
    class runtime_error
    class invalid_argument

    class PoliticaControle {
        <<interface>>
        +decidir(Aquisicao) Atuacao*
        +nome() string*
    }

    class PoliticaLigaDesliga {
        <<etapa 02>>
        -Atuacao ultimaDecisao
        +decidir(Aquisicao) Atuacao
    }

    class PoliticaProporcional {
        <<etapa 02>>
        -double kp
        +decidir(Aquisicao) Atuacao
    }

    class GerenciadorComandos {
        <<etapa 02>>
        -string sessao
        -int64 proximoId
        -optional~ComandoAtuacao~ pendente
        +emitir(sessao, Atuacao) ComandoAtuacao
        +atualizar(Aquisicao)
    }

    class ComandoAtuacao {
        <<etapa 02>>
        -string sessao
        -int64 id
        -Atuacao atuacao
        -Situacao situacao
        +confirmarCom(ultimoComando)
    }

    class AvaliadorAlarmes {
        <<etapa 02>>
        -vector~RegraLimite~ regras
        +avaliar(Aquisicao) vector~Alarme~
    }

    class RegraLimite {
        <<etapa 02>>
        -string codigo
        -string grandeza
        -double limite
        -Direcao direcao
        -string severidade
        +avaliar(Aquisicao) optional~Alarme~
    }

    class Alarme {
        <<etapa 02>>
        -string codigo
        -string mensagem
        -string severidade
    }

    class RepositorioEstado {
        <<etapa 02>>
        +carregar() EstadoControlador
        +salvar(EstadoControlador)
    }

    Controlador ..> ResultadoCiclo
    Controlador ..> LeitorAquisicao : usa
    Controlador ..> Telemetria : usa
    Controlador ..> ArquivoJson : grava telemetria
    LeitorAquisicao ..> ArquivoJson : le planta.json
    LeitorAquisicao ..> Aquisicao : cria
    Telemetria ..> Aquisicao
    Aquisicao *-- Medicao
    Aquisicao *-- Atuacao
    runtime_error <|-- ErroAquisicao
    runtime_error <|-- ErroArquivoJson
    invalid_argument <|-- ErroArgumentos
    OpcoesCli ..> ErroArgumentos : lanca

    Controlador o-- PoliticaControle
    Controlador *-- GerenciadorComandos
    Controlador *-- AvaliadorAlarmes
    Controlador *-- RepositorioEstado
    PoliticaControle <|.. PoliticaLigaDesliga
    PoliticaControle <|.. PoliticaProporcional
    GerenciadorComandos *-- ComandoAtuacao
    ComandoAtuacao *-- Atuacao
    AvaliadorAlarmes *-- RegraLimite
    RegraLimite ..> Alarme : cria
    RepositorioEstado ..> ArquivoJson
```

Os métodos marcados com `$` são estáticos. Na etapa 01, `LeitorAquisicao`,
`ArquivoJson` e `Telemetria` não guardam estado, por isso o `Controlador` só
depende deles (linha tracejada), sem possuí-los.

## 4. Fluxo de um ciclo

### 4.1. Implementado na etapa 01

1. `LeitorAquisicao::ler` lê `planta.json`. Se falhar (`ErroAquisicao`), o `main` informa o
   diagnóstico na saída de erro, retorna 1 e **nada é gravado**.
2. Se a sessão/ciclo for igual à última publicada por este processo, `processarCiclo`
   devolve `Repetido` e não grava nada.
3. `Telemetria::montar` copia a origem e acrescenta `alarmes` (vazia nesta etapa).
4. `ArquivoJson::gravarAtomico` publica `telemetria.json`.
5. Só depois de publicar, o `Controlador` guarda a sessão/ciclo. Se a gravação falhar,
   a próxima chamada tenta a mesma aquisição de novo.

### 4.2. Planejado para a etapa 02

1. `LeitorAquisicao` lê `planta.json` (como acima).
2. `RepositorioEstado` informa a última sessão/ciclo processada, inclusive entre execuções
   `--uma-vez`. Se for o mesmo par, o controlador não emite comando novo.
3. Se a sessão mudou, `GerenciadorComandos` descarta os ids e o comando pendente da sessão anterior.
4. `GerenciadorComandos` confere `ultimo_comando` para confirmar o comando pendente.
5. `PoliticaControle::decidir` calcula a `Atuacao`.
6. `GerenciadorComandos` cria o `ComandoAtuacao` com o próximo id, e `ArquivoJson` grava `comando_planta.json`.
7. `AvaliadorAlarmes` gera a lista de alarmes.
8. `ArquivoJson` grava `telemetria.json`.
9. `RepositorioEstado` salva a sessão/ciclo processada, o último id e a memória da política.

## 5. Padrões adotados e justificativa

| Padrão | Problema que resolve | Participantes | Como será testado | Alternativa mais simples e por que não |
|---|---|---|---|---|
| **Strategy** | trocar a regra de decisão sem alterar o `Controlador` | `PoliticaControle`, `PoliticaLigaDesliga`, `PoliticaProporcional`, `Controlador` | mesma `Aquisicao` → decisões diferentes nas duas políticas; fronteiras da faixa; limites 0–100 | um `if (modo == ...)` dentro do `Controlador`: mistura as duas regras, cresce a cada política nova e não permite testar cada política isolada |
| **Command** | dar identidade e rastreio à solicitação de atuação: pedido escrito ≠ pedido aceito ≠ atuação observada | `ComandoAtuacao`, `GerenciadorComandos` | id crescente; confirmação por `ultimo_comando`; releitura sem novo id; sessão nova recomeça | gravar só os percentuais no arquivo: não seria possível saber se a planta aceitou nem tratar a releitura |
| **Repository** | isolar onde e como o estado é guardado entre execuções | `RepositorioEstado`, `ArquivoJson` | salvar e carregar em diretório temporário; arquivo inválido volta ao estado inicial | ler e gravar o JSON direto no `Controlador`: mistura a persistência com a decisão e dificulta o teste |

No Command, a solicitação vira um objeto com identidade e ciclo de vida. Quem
"executa" a solicitação é a planta, em outro processo, por isso não existe um
método `executar()`: a confirmação chega pelo `ultimo_comando` da aquisição seguinte.

## 6. Decisões da etapa 01

- **Objetos de valor imutáveis** (`Medicao`, `Atuacao`): uma medição registra um fato de um
  ciclo. Sem setters, a invariante é verificada em um só lugar, o construtor.
- **Cada regra no objeto que tem a informação**: a `Medicao` valida uma leitura, a `Aquisicao`
  valida o conjunto, o `LeitorAquisicao` valida a forma do JSON.
- **Campos extras são recusados** no `planta.json`. Vantagem: qualquer desvio do contrato
  é detectado. Custo: uma planta atualizada com campos novos exige atualizar o controlador.
- **`sem_comando`** é aceito em `motivo_seguro`, embora não esteja listado no contrato,
  porque é o valor inicial usado por `planta/simulador.py`.
- **Lógica fora do `main`**: o Makefile não liga `main.o` aos testes autorais, então tudo
  que precisa de teste fica em classes (`Controlador`, `OpcoesCli`).

## 7. Alternativas avaliadas e não adotadas

- **Observer para os alarmes.** Ter vários alarmes significa ter várias **regras**,
  não vários **interessados**. No controlador, a única consumidora dos alarmes é a
  telemetria, e o fluxo é linear. Um Observer com um único observador não resolveria
  nenhum problema. As várias regras são tratadas com uma lista de `RegraLimite`.
  O Observer passaria a ter necessidade real se o projeto emitisse **eventos de mudança**
  ("alarme ativou" / "alarme normalizou") para vários destinos, como log, telemetria e
  contador. Nesse caso, seria preciso testar que a releitura de um ciclo não repete o evento.
  Esse uso fica registrado como possível extensão.
- **Hierarquia de sensores** (`Sensor` → `SensorNivel`, `SensorTemperatura`). As duas grandezas
  diferem só nos dados (tag, unidade, faixa), não no comportamento. Por isso uma única
  `Medicao` parametrizada basta. O enunciado também dispensa hierarquias artificiais.
- **PID como segunda política.** Seria mais difícil de testar e de justificar em um modelo didático,
  e o liga-desliga e o proporcional já têm comportamentos claramente distintos.
- **Instalar a nlohmann/json pelo `apt`.** Exigiria instalar em cada máquina e na CI.
  Copiar o cabeçalho único para `vendor/` compila em qualquer ambiente.
