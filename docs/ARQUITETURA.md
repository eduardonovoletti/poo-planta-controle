# Arquitetura do controlador C++

Este documento descreve o desenho implementado do controlador.
A coluna **Etapa** das tabelas indica quando cada classe entrou.
O documento é atualizado sempre que o código muda o desenho.
Os parâmetros (alvos, faixas, alarmes e prazos) estão em [CENARIO.md](CENARIO.md).

## 1. Restrições que vêm do contrato e dos testes fornecidos

- CLI: `controlador --dados DIR [--uma-vez] [--intervalo-ms N] [--politica liga-desliga|proporcional]`.
  `--uma-vez` processa uma aquisição e encerra. Sem essa opção, o controlador relê
  `planta.json` a cada `N` ms (padrão 500) até Ctrl+C. A política padrão é `liga-desliga`.
- Códigos de retorno: `0` ok (inclusive aquisição repetida ou obsoleta); `1` aquisição ou
  arquivo inválido, ou falha ao gravar; `2` argumentos inválidos.
  Mensagens normais vão para a saída padrão, e diagnósticos para a saída de erro.
- Entrada inválida (`{`, `null`, `[]`, `{}`, arquivo ausente) faz o programa retornar código
  diferente de 0 e **não grava nada**: nem telemetria, nem comando, nem estado.
- A telemetria segue o contrato e acrescenta um campo próprio, `comando_solicitado`
  (extensão documentada na seção 6.1), para o supervisório mostrar a confirmação.
- No máximo **um comando novo por aquisição**. Reler o mesmo par sessão/ciclo não gera
  comando. Como cada `--uma-vez` é um processo novo, essa memória fica em
  `dados/controlador_estado.json`, escrito apenas pelo controlador.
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
| `Telemetria` | monta `telemetria.json`: copia os 9 campos de origem e acrescenta `alarmes` (`codigo`, `mensagem`, `severidade`) e `comando_solicitado` | serialização de saída | 01 (alarmes e comando na 02) |
| `OpcoesCli` | interpreta os argumentos da linha de comando, inclusive `--politica` | — | 01 (cresce na 02) |
| `Controlador` | coordena um ciclo, sem fazer o trabalho das partes: lê, confere repetição, observa comandos, publica telemetria, decide, emite e salva o estado; não emite comando para aquisição obsoleta | composição | 01 (cresce na 02) |
| `ErroAquisicao`, `ErroArquivoJson`, `ErroArgumentos` | um tipo de exceção por fronteira, para o `main` decidir o código de retorno | hierarquia de exceções | 01 |
| `main.cpp` | interpreta os argumentos, cria a política e o `Controlador`, imprime mensagens e devolve o código de retorno | — | 01 |
| `PoliticaControle` | interface: `decidir`, `nome`, `memoria`, `restaurar`; fábrica `criar(nome)` | **Strategy** (abstração) | 02 |
| `PoliticaLigaDesliga` | histerese: abaixo da faixa 100 %, acima 0 %, dentro (bordas incluídas) mantém a última decisão | Strategy concreta, com estado | 02 |
| `PoliticaProporcional` | base + Kp × (alvo − medição), limitada a 0–100 | Strategy concreta, sem estado | 02 |
| `ComandoAtuacao` | sessão, id, ciclo de emissão, `Atuacao` e situação (pendente, confirmado ou expirado); `acompanhar` aplica o que a planta informou; gera o documento de `comando_planta.json` | **Command** | 02 |
| `GerenciadorComandos` | observa a aquisição (sessão nova descarta ids; confirma por `ultimo_comando`), gera o próximo id e garante um comando por aquisição | ciclo de vida do Command | 02 |
| `Alarme` | código, mensagem e severidade (`aviso` ou `critico`) | objeto de valor imutável | 02 |
| `RegraLimite` | uma regra de alarme: código, grandeza, limite, direção (≤ ou ≥) e severidade; limites inclusivos | regra parametrizada | 02 |
| `AvaliadorAlarmes` | aplica a lista de `RegraLimite` e devolve os `Alarme` ativos; `doCenario()` cria as três regras do cenário | composição | 02 |
| `RepositorioEstado` + `EstadoControlador` | carrega e salva a última sessão/ciclo processada, o último comando e a memória da política; arquivo inválido volta ao estado inicial com aviso | **Repository** | 02 |

## 3. Diagrama de classes (UML)

```mermaid
classDiagram
    direction LR

    class Controlador {
        -path dados
        -unique_ptr~PoliticaControle~ politica
        -AvaliadorAlarmes avaliador
        -RepositorioEstado repositorio
        +Controlador(dados, politica)
        +processarCiclo() ResultadoCiclo
        +processarCiclo(agora) ResultadoCiclo
        +obsoleta(Aquisicao, agora)$ bool
        +ultimoComando() optional~ComandoAtuacao~
        +alarmesPublicados() vector~Alarme~
        +avisoEstado() optional~string~
    }

    class ResultadoCiclo {
        <<enumeration>>
        Processado
        Obsoleta
        Repetido
    }

    class OpcoesCli {
        +path dados
        +bool umaVez
        +int intervaloMs
        +string politica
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
        +montar(Aquisicao, alarmes, comandoSolicitado)$ json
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
        +memoria() optional~Atuacao~*
        +restaurar(memoria)*
        +criar(nome)$ unique_ptr~PoliticaControle~
    }

    class PoliticaLigaDesliga {
        -Faixa nivel
        -Faixa temperatura
        -Atuacao ultimaDecisao
        +decidir(Aquisicao) Atuacao
        +decidirAtuador(medicao, faixa, anterior)$ double
    }

    class PoliticaProporcional {
        -ParametrosProporcional nivel
        -ParametrosProporcional temperatura
        +decidir(Aquisicao) Atuacao
        +calcular(medicao, parametros)$ double
    }

    class GerenciadorComandos {
        -optional~ComandoAtuacao~ ultimo
        -optional~string~ sessaoObservada
        -int64 cicloObservado
        -int64 ultimoComandoDaPlanta
        -bool podeEmitir
        +observar(Aquisicao)
        +emitir(Atuacao) ComandoAtuacao
    }

    class ComandoAtuacao {
        -string sessao
        -int64 id
        -int64 cicloEmissao
        -Atuacao atuacao
        -SituacaoComando situacao
        +PRAZO_CICLOS$ = 5
        +acompanhar(ultimoComando, cicloAtual, plantaExpirou) SituacaoComando
        +paraContrato() json
    }

    class SituacaoComando {
        <<enumeration>>
        Pendente
        Confirmado
        Expirado
    }

    class AvaliadorAlarmes {
        -vector~RegraLimite~ regras
        +avaliar(Aquisicao) vector~Alarme~
        +doCenario()$ AvaliadorAlarmes
    }

    class RegraLimite {
        -string codigo
        -string grandeza
        -Direcao direcao
        -double limite
        -string severidade
        -string mensagem
        +violada(valor) bool
        +avaliar(Aquisicao) optional~Alarme~
    }

    class Alarme {
        -string codigo
        -string mensagem
        -string severidade
    }

    class RepositorioEstado {
        -path arquivo
        -optional~string~ aviso
        +carregar() EstadoControlador
        +salvar(EstadoControlador)
    }

    class EstadoControlador {
        +optional~string~ sessao
        +optional~int64~ ciclo
        +optional~ComandoAtuacao~ comando
        +optional~string~ politica
        +optional~Atuacao~ memoriaPolitica
    }

    Controlador ..> ResultadoCiclo
    Controlador ..> LeitorAquisicao : usa
    Controlador ..> Telemetria : usa
    Controlador ..> ArquivoJson : grava telemetria e comando
    Controlador ..> GerenciadorComandos : cria a cada ciclo
    LeitorAquisicao ..> ArquivoJson : le planta.json
    LeitorAquisicao ..> Aquisicao : cria
    Telemetria ..> Aquisicao
    Telemetria ..> Alarme
    Telemetria ..> ComandoAtuacao : comando_solicitado
    Aquisicao *-- Medicao
    Aquisicao *-- Atuacao
    runtime_error <|-- ErroAquisicao
    runtime_error <|-- ErroArquivoJson
    invalid_argument <|-- ErroArgumentos
    OpcoesCli ..> ErroArgumentos : lanca

    Controlador o-- PoliticaControle
    Controlador *-- AvaliadorAlarmes
    Controlador *-- RepositorioEstado
    PoliticaControle <|.. PoliticaLigaDesliga
    PoliticaControle <|.. PoliticaProporcional
    GerenciadorComandos *-- ComandoAtuacao
    ComandoAtuacao *-- Atuacao
    ComandoAtuacao ..> SituacaoComando
    AvaliadorAlarmes *-- RegraLimite
    RegraLimite ..> Alarme : cria
    RepositorioEstado ..> EstadoControlador : carrega e salva
    RepositorioEstado ..> ArquivoJson
    EstadoControlador *-- ComandoAtuacao
```

Os métodos marcados com `$` são estáticos e os marcados com `*` são abstratos.
`LeitorAquisicao`, `ArquivoJson` e `Telemetria` não guardam estado, por isso o `Controlador`
só depende deles (linha tracejada), sem possuí-los. O `GerenciadorComandos` é criado em cada
ciclo a partir do estado salvo, por isso também aparece como dependência.

## 4. Fluxo de um ciclo (etapa 02)

1. `LeitorAquisicao::ler` lê `planta.json`. Se falhar (`ErroAquisicao`), o `main` informa o
   diagnóstico na saída de erro, retorna 1 e **nada é gravado**.
2. `RepositorioEstado::carregar` lê `controlador_estado.json`. Se o par sessão/ciclo for o
   mesmo, `processarCiclo` devolve `Repetido` e não grava nada.
3. Se a sessão mudou, o comando salvo e a memória da política são descartados.
4. `GerenciadorComandos::observar` acompanha o último comando: confirmado se
   `ultimo_comando >= id`; expirado se a planta informa `comando_expirado` para esse id ou se
   ele ficou pendente por 5 ciclos.
5. A política restaura a memória salva, se ela foi gravada pela mesma política.
6. Se a aquisição tem mais de 3 s (`Controlador::obsoleta`), não há comando novo (`Obsoleta`).
   Caso contrário, `PoliticaControle::decidir` calcula a `Atuacao` e
   `GerenciadorComandos::emitir` cria o comando com o próximo id, ainda só em memória.
7. `AvaliadorAlarmes` gera a lista de alarmes. `telemetria.json` é publicada com os alarmes e
   o `comando_solicitado`; depois, se houve comando novo, `comando_planta.json` é gravado.
8. `RepositorioEstado::salvar` guarda a sessão/ciclo, o último comando e a memória da política.

O estado é relido no começo de cada ciclo e só é salvo no fim. Se uma gravação falhar no
meio, o ciclo não fica registrado. A próxima chamada refaz o mesmo ciclo a partir do mesmo
estado e chega ao mesmo id e à mesma decisão, então o comando não é duplicado.

## 5. Padrões adotados e justificativa

| Padrão | Problema que resolve | Participantes | Como é testado | Alternativa mais simples e por que não |
|---|---|---|---|---|
| **Strategy** | trocar a regra de decisão sem alterar o `Controlador` | `PoliticaControle`, `PoliticaLigaDesliga`, `PoliticaProporcional`, `Controlador` | `autorais_politicas`: mesma `Aquisicao` (nível 58 % com a bomba ligada) → 100 % no liga-desliga e 53,3 % no proporcional; bordas da faixa; limites 0–100 | um `if (modo == ...)` dentro do `Controlador`: mistura as duas regras, cresce a cada política nova e não permite testar cada política isolada |
| **Command** | dar identidade e rastreio à solicitação de atuação: pedido escrito ≠ pedido aceito ≠ atuação observada | `ComandoAtuacao`, `GerenciadorComandos` | `autorais_comandos` e `autorais_controlador`: id crescente; confirmação por `ultimo_comando`; expiração (aviso da planta e prazo de 5 ciclos); releitura sem novo id; sessão nova recomeça; reconciliação do id; confirmação visível na telemetria | gravar só os percentuais no arquivo: não seria possível saber se a planta aceitou nem tratar a releitura |
| **Repository** | isolar onde e como o estado é guardado entre execuções | `RepositorioEstado`, `EstadoControlador`, `ArquivoJson` | `autorais_repositorio_estado`: salvar e carregar em pasta temporária; 20 arquivos inválidos voltam ao estado inicial com aviso | ler e gravar o JSON direto no `Controlador`: mistura a persistência com a decisão e dificulta o teste |

No Command, a solicitação vira um objeto com identidade e ciclo de vida. Quem
"executa" a solicitação é a planta, em outro processo, por isso não existe um
método `executar()`: a confirmação chega pelo `ultimo_comando` da aquisição seguinte, e a
expiração, pelo `motivo_seguro` ou pelo prazo. "Emissão não prova aplicação" (enunciado,
seção 5): por isso o comando começa pendente e só fica confirmado pela planta.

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

## 6.1. Decisões da etapa 02

- **Aquisição obsoleta (> 3 s) não gera comando** ([CENARIO.md](CENARIO.md), seção 6.2). A
  telemetria é publicada, o ciclo fica registrado e o `main` avisa na saída de erro com retorno 0.
  O limite é estrito: 3 s exatos ainda emitem. Timestamp no futuro conta como idade zero.
- **Reconciliação do id**: próximo id = `max(id do último comando salvo, ultimo_comando da
  planta) + 1`, na mesma sessão. Assim o id é sempre maior que qualquer id que a planta já
  aceitou, mesmo se o arquivo de estado se perdeu, ficou atrasado ou foi corrompido.
- **Um comando por aquisição nova**, mesmo quando a decisão não muda. O comando precisa ser
  renovado, porque a planta zera os atuadores depois de 5 ciclos sem id novo.
- **Situação do comando: pendente → confirmado → expirado.** Um comando é **expirado** em
  dois casos. No primeiro, a planta o aceitou e depois informou `motivo_seguro:
  comando_expirado` com `ultimo_comando == id`, ou seja, nenhum comando posterior foi aceito.
  Isso acontece, por exemplo, quando o controlador ficou parado ou só recebeu dados velhos. No
  segundo, o comando ficou pendente por 5 ciclos (prazo padrão da planta) sem ser aceito.
  Expirado é final. Em operação normal o comando é renovado a cada ciclo, então a expiração só
  aparece quando o controlador deixa de emitir. "Recusado" foi avaliado e descartado: o
  `erro_comando` da planta continua com o erro antigo até um comando ser aceito, então o
  controlador poderia acusar como recusado um comando que a planta ainda nem leu.
- **Estado relido a cada ciclo e salvo só no fim.** Assim o modo contínuo e as execuções
  `--uma-vez` seguem o mesmo caminho, e uma falha no meio do ciclo não deixa estado parcial.
- **Decide em memória, depois grava: telemetria → comando → estado.** Se uma gravação falhar,
  a próxima tentativa refaz o ciclo a partir do mesmo estado e chega à mesma telemetria e ao
  mesmo comando, com o mesmo id.
- **Sessão nova descarta a memória da política** e o comando salvo: a planta reiniciou do
  estado inicial, então a última decisão anterior não descreve mais o tanque.
- **A memória da política só é restaurada se foi gravada pela mesma política.** Com as
  políticas atuais, essa checagem não muda o resultado, porque só o liga-desliga tem memória e
  o proporcional salva memória nula. Ela protege uma futura política com estado e está
  registrada como lacuna de teste na matriz.
- **Estado inválido não derruba o controlador**: o repositório volta ao estado inicial e
  informa o motivo. O custo é perder o registro do último ciclo, então o mesmo ciclo pode
  gerar um comando a mais, com id novo e válido.
- **Política padrão: liga-desliga.** Os testes do professor chamam o controlador sem
  `--politica`. O liga-desliga produz efeitos bem visíveis na demonstração.
- **Extensão do contrato: `comando_solicitado` na telemetria.** O enunciado pede para mostrar
  a confirmação do comando (requisitos 5 e 8), e o supervisório só lê a telemetria. Por isso a
  telemetria ganha um 11º campo, separado de `atuadores` (que continua sendo a atuação
  observada), como a seção 4 do contrato exige:
  `{"id", "ciclo_emissao", "atuadores": {"bomba", "aquecedor"}, "situacao"}` ou `null`.
  É o último comando do controlador depois do ciclo: em operação normal, o pedido deste ciclo
  (pendente), que a planta confirma no ciclo seguinte (`ultimo_comando == id`). Em ciclo
  obsoleto, é o comando anterior com a situação atualizada. O supervisório confirma
  comparando `comando_solicitado.id` com `ultimo_comando` e deve aceitar a ausência do campo,
  porque o teste fornecido monta telemetria sem ele.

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
