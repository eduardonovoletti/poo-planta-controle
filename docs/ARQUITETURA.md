# Arquitetura do controlador C++

Este documento é o plano da etapa 00. As classes serão implementadas nas etapas 01 e 02,
e este documento será atualizado sempre que o código mudar o desenho.
Os parâmetros (alvos, faixas, alarmes e prazos) estão em [CENARIO.md](CENARIO.md).

## 1. Restrições que vêm do contrato e dos testes fornecidos

- A CLI é `controlador --dados DIR --uma-vez [--politica liga-desliga|proporcional]`.
  `--uma-vez` processa uma aquisição e encerra. Sem essa opção, o controlador repete o ciclo continuamente.
- Entrada inválida (`{`, `null`, `[]`, `{}`, arquivo ausente) faz o programa retornar código
  diferente de 0 e **não sobrescreve** a `telemetria.json` anterior.
- O controlador relê o mesmo par sessão/ciclo sem emitir comando novo. Como cada
  `--uma-vez` é um processo novo, essa memória precisa ficar em arquivo
  (`dados/controlador_estado.json`, escrito apenas pelo controlador).
- O JSON é tratado com a biblioteca nlohmann/json (cabeçalho único em `controlador/include/`),
  nunca com expressões regulares.

## 2. Classes e responsabilidades

| Classe | Responsabilidade | Conceito de POO / padrão |
|---|---|---|
| `Medicao` | tag, tipo, valor, unidade e status de uma leitura; o construtor recusa valor não finito, fora de 0–100 ou com unidade incompatível | encapsulamento com invariante |
| `Aquisicao` | snapshot de um `planta.json`: sessão, ciclo, timestamp, medições, atuadores observados, último comando, erro e motivo seguro; compara identidade por sessão/ciclo | encapsulamento |
| `LeitorAquisicao` | lê `planta.json`, faz o parsing e monta a `Aquisicao`; em qualquer falha lança `ErroAquisicao` | fronteira de entrada |
| `Atuacao` | percentuais da bomba e do aquecedor, sempre limitados a 0–100 | objeto de valor |
| `PoliticaControle` | interface: `Atuacao decidir(const Aquisicao&)` | **Strategy** (abstração) |
| `PoliticaLigaDesliga` | histerese: abaixo da faixa 100 %, acima 0 %, dentro mantém a última decisão | Strategy concreta, com estado |
| `PoliticaProporcional` | base + Kp × (alvo − medição), limitada a 0–100 | Strategy concreta, sem estado |
| `ComandoAtuacao` | sessão, id, `Atuacao` e situação (pendente, confirmado ou expirado) | **Command** |
| `GerenciadorComandos` | gera o próximo id, acompanha o comando pendente, confirma por `ultimo_comando` e reinicia ao mudar de sessão | ciclo de vida do Command |
| `RegraLimite` | uma regra de alarme: código, grandeza, limite, direção (≤ ou ≥) e severidade | regra parametrizada |
| `AvaliadorAlarmes` | aplica a lista de `RegraLimite` e devolve os `Alarme` ativos | composição |
| `Alarme` | código, mensagem e severidade | objeto de valor |
| `RepositorioEstado` | carrega e salva a última sessão/ciclo processada, o último id e a memória da política | **Repository** |
| `ArquivoJson` | lê JSON e grava de forma atômica (temporário + `rename`) | fronteira de saída |
| `Controlador` | coordena um ciclo, sem fazer o trabalho das partes | composição |
| `main.cpp` | interpreta os argumentos e monta o `Controlador` | — |

## 3. Diagrama de classes (UML)

```mermaid
classDiagram
    direction LR

    class Controlador {
        -LeitorAquisicao leitor
        -unique_ptr~PoliticaControle~ politica
        -GerenciadorComandos comandos
        -AvaliadorAlarmes alarmes
        -RepositorioEstado estado
        +processarCiclo() ResultadoCiclo
    }

    class LeitorAquisicao {
        +ler(caminho) Aquisicao
    }

    class Aquisicao {
        -string sessao
        -int ciclo
        -string timestamp
        -vector~Medicao~ medicoes
        -Atuacao atuadoresObservados
        -int ultimoComando
        +mesmaIdentidade(sessao, ciclo) bool
        +medicao(tipo) Medicao
    }

    class Medicao {
        -string tag
        -string tipo
        -double valor
        -string unidade
        -string status
        +Medicao(tag, tipo, valor, unidade, status)
        +valor() double
    }

    class Atuacao {
        -double bomba
        -double aquecedor
        +Atuacao(bomba, aquecedor)
    }

    class PoliticaControle {
        <<interface>>
        +decidir(Aquisicao) Atuacao*
        +nome() string*
    }

    class PoliticaLigaDesliga {
        -Atuacao ultimaDecisao
        +decidir(Aquisicao) Atuacao
    }

    class PoliticaProporcional {
        -double kp
        +decidir(Aquisicao) Atuacao
    }

    class GerenciadorComandos {
        -string sessao
        -int proximoId
        -optional~ComandoAtuacao~ pendente
        +emitir(sessao, Atuacao) ComandoAtuacao
        +atualizar(Aquisicao)
    }

    class ComandoAtuacao {
        -string sessao
        -int id
        -Atuacao atuacao
        -Situacao situacao
        +confirmarCom(ultimoComando)
    }

    class AvaliadorAlarmes {
        -vector~RegraLimite~ regras
        +avaliar(Aquisicao) vector~Alarme~
    }

    class RegraLimite {
        -string codigo
        -string grandeza
        -double limite
        -Direcao direcao
        -string severidade
        +avaliar(Aquisicao) optional~Alarme~
    }

    class Alarme {
        -string codigo
        -string mensagem
        -string severidade
    }

    class RepositorioEstado {
        +carregar() EstadoControlador
        +salvar(EstadoControlador)
    }

    class ArquivoJson {
        +ler(caminho) json
        +gravarAtomico(caminho, json)
    }

    Controlador *-- LeitorAquisicao
    Controlador o-- PoliticaControle
    Controlador *-- GerenciadorComandos
    Controlador *-- AvaliadorAlarmes
    Controlador *-- RepositorioEstado
    PoliticaControle <|.. PoliticaLigaDesliga
    PoliticaControle <|.. PoliticaProporcional
    LeitorAquisicao ..> Aquisicao : cria
    LeitorAquisicao ..> ArquivoJson
    Aquisicao *-- Medicao
    Aquisicao *-- Atuacao
    GerenciadorComandos *-- ComandoAtuacao
    ComandoAtuacao *-- Atuacao
    AvaliadorAlarmes *-- RegraLimite
    RegraLimite ..> Alarme : cria
    RepositorioEstado ..> ArquivoJson
```

## 4. Fluxo de um ciclo

1. `LeitorAquisicao` lê `planta.json`. Se falhar, o programa informa o diagnóstico,
   retorna código diferente de 0 e **não grava** telemetria nem comando.
2. `RepositorioEstado` informa a última sessão/ciclo processada. Se for o mesmo par,
   o controlador não emite comando novo.
3. Se a sessão mudou, `GerenciadorComandos` descarta os ids e o comando pendente da sessão anterior.
4. `GerenciadorComandos` confere `ultimo_comando` para confirmar o comando pendente.
5. `PoliticaControle::decidir` calcula a `Atuacao`.
6. `GerenciadorComandos` cria o `ComandoAtuacao` com o próximo id, e `ArquivoJson` grava `comando_planta.json`.
7. `AvaliadorAlarmes` gera a lista de alarmes.
8. `ArquivoJson` grava `telemetria.json`, que copia a origem e acrescenta `alarmes`.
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

## 6. Alternativas avaliadas e não adotadas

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
