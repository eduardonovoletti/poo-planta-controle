# Arquitetura do controlador C++ e do supervisório

Este documento descreve o desenho implementado do controlador (seções 1 a 7) e do
supervisório em Python (seção 8).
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

## 8. Supervisório em Python (etapa 03)

### 8.1. Restrições

- A tela lê **somente** `dados/telemetria.json`. Ela não lê `planta.json`, não grava
  comandos e não recalcula a política (enunciado, seção 5).
- O único arquivo que o supervisório escreve é o seu histórico, `dados/historico.sqlite3`.
  Assim cada arquivo continua com um único escritor.
- `make supervisor` roda `streamlit run supervisor/app.py`; a pasta vem de `POO_DADOS`
  (padrão `dados`), a mesma variável que o teste fornecido usa.
- Toda a lógica fica fora de `app.py`, em classes testáveis sem abrir a tela. A tela só
  coordena e desenha.

### 8.2. Classes e responsabilidades

| Classe | Arquivo | Responsabilidade | Conceito de POO / padrão |
|---|---|---|---|
| `LeitorTelemetria` | `supervisor/telemetria.py` | lê `telemetria.json` e converte em `Telemetria`; recusa JSON inválido, `NaN`/`Infinity`, campos faltando ou desconhecidos, tipos errados (`true` não é inteiro), unidade incompatível, valor fora de 0–100, timestamp fora do formato; toda falha vira `ErroTelemetria` | fronteira de entrada, como o `LeitorAquisicao` do C++ |
| `Telemetria`, `Leitura`, `Atuadores`, `Alarme`, `ComandoSolicitado` | `supervisor/telemetria.py` | snapshot validado e imutável; `idade(agora)` (futuro conta como zero) e `confirmacao()` | objetos de valor imutáveis (`dataclass(frozen=True)`) |
| `Confirmacao` | `supervisor/telemetria.py` | estado do último comando para a tela: `sem_comando`, `aguardando`, `confirmado` ou `expirado`, com o texto | objeto de valor |
| `MonitorAquisicao`, `Diagnostico` | `supervisor/diagnostico.py` | `AQUISICAO_OBSOLETA` (idade > 3 s, estrito) e `AQUISICAO_INDISPONIVEL` (telemetria ausente ou inválida) | encapsula o limite de obsolescência |
| `RepositorioHistorico`, `RegistroHistorico` | `supervisor/historico.py` | registra cada aquisição uma única vez por sessão/ciclo; consulta por sessão e últimos N ciclos; lista sessões; conta | **Repository** |
| `exportar_csv` | `supervisor/historico.py` | CSV com cabeçalho e exatamente os registros consultados | função pura |
| `ErroTelemetria`, `ErroHistorico` | — | uma exceção por fronteira, para a tela mostrar erro em vez de cair | hierarquia de exceções |
| `app.py` | `supervisor/app.py` | lê, diagnostica, registra e desenha: aquisição (origem e idade), leituras, atuação observada e solicitada, confirmação, alarmes, gráficos, histórico e exportação | coordenação, sem regra de negócio |

### 8.3. Diagrama de classes (UML)

```mermaid
classDiagram
    direction LR

    class LeitorTelemetria {
        +ler(caminho)$ Telemetria
        +converter(documento)$ Telemetria
        +converter_timestamp(texto)$ datetime
    }

    class Telemetria {
        +str sessao
        +int ciclo
        +datetime timestamp
        +tuple~Leitura~ leituras
        +Atuadores atuadores
        +int ultimo_comando
        +str erro_comando
        +str motivo_seguro
        +tuple~Alarme~ alarmes
        +ComandoSolicitado comando_solicitado
        +leitura(tipo) Leitura
        +idade(agora) float
        +confirmacao() Confirmacao
    }

    class Leitura {
        +str tag
        +str tipo
        +float valor
        +str unidade
        +str status
    }

    class Atuadores {
        +float bomba
        +float aquecedor
    }

    class Alarme {
        +str codigo
        +str mensagem
        +str severidade
    }

    class ComandoSolicitado {
        +int id
        +int ciclo_emissao
        +Atuadores atuadores
        +str situacao
    }

    class Confirmacao {
        +str estado
        +str texto
    }

    class MonitorAquisicao {
        -float limite
        +obsoleta(telemetria, agora) bool
        +avaliar(telemetria, agora) Diagnostico
        +indisponivel(erro)$ Diagnostico
    }

    class Diagnostico {
        +str codigo
        +str mensagem
        +str severidade
    }

    class RepositorioHistorico {
        -Path caminho
        +registrar(telemetria) bool
        +consultar(sessao, ultimos) list~RegistroHistorico~
        +sessoes() list~str~
        +contar(sessao) int
    }

    class RegistroHistorico {
        +str sessao
        +int ciclo
        +str timestamp
        +float nivel
        +float temperatura
        +float bomba
        +float aquecedor
        +int ultimo_comando
        +int comando_id
        +str comando_situacao
        +str alarmes
        +de_telemetria(telemetria)$ RegistroHistorico
    }

    class app {
        <<modulo Streamlit>>
        +painel(dados)
        +main()
    }

    class ErroTelemetria
    class ErroHistorico
    class ValueError
    class RuntimeError

    LeitorTelemetria ..> Telemetria : cria
    LeitorTelemetria ..> ErroTelemetria : lanca
    Telemetria *-- Leitura
    Telemetria *-- Atuadores
    Telemetria *-- Alarme
    Telemetria *-- ComandoSolicitado
    ComandoSolicitado *-- Atuadores
    Telemetria ..> Confirmacao : cria
    MonitorAquisicao ..> Telemetria : avalia
    MonitorAquisicao ..> Diagnostico : cria
    RepositorioHistorico ..> RegistroHistorico : grava e devolve
    RegistroHistorico ..> Telemetria : copia
    RepositorioHistorico ..> ErroHistorico : lanca
    ValueError <|-- ErroTelemetria
    RuntimeError <|-- ErroHistorico
    app ..> LeitorTelemetria
    app ..> MonitorAquisicao
    app ..> RepositorioHistorico
```

### 8.4. Fluxo de uma atualização da tela

A parte dinâmica da página é um `st.fragment` que roda de novo a cada 1 s (dá para
desligar na própria tela). Em cada atualização:

1. `LeitorTelemetria.ler` lê `telemetria.json`. Se falhar, a tela mostra
   `AQUISICAO_INDISPONIVEL` com o motivo, não mostra leitura atual e não registra nada.
2. `RepositorioHistorico` abre (e cria, se preciso) `historico.sqlite3`. Se o banco estiver
   corrompido, a tela mostra o erro e continua mostrando a telemetria.
3. `MonitorAquisicao.avaliar` mostra `AQUISICAO_OBSOLETA` se a idade passa de 3 s.
4. `RepositorioHistorico.registrar` grava a aquisição. Se o par sessão/ciclo já existe, nada muda.
5. A tela mostra origem (sessão, ciclo, instante) e idade, a tabela de leituras com unidades,
   a atuação observada ao lado da solicitada, a confirmação, os alarmes, os dois gráficos
   (nível e temperatura por ciclo), a tabela do histórico e o botão de exportação CSV.
   A consulta do histórico (sessão e últimos N ciclos) é a mesma que alimenta a tabela,
   os gráficos e o CSV. O seletor de sessão começa na sessão da telemetria atual.

### 8.5. Repository no supervisório

| Padrão | Problema que resolve | Participantes | Como é testado | Alternativa mais simples e por que não |
|---|---|---|---|---|
| **Repository** | guardar e consultar o histórico sem a tela conhecer SQL, e definir a identidade do registro | `RepositorioHistorico`, `RegistroHistorico`, `app.py` | `autorais_historico`: deduplicação, sessão nova, ordem por ciclo, últimos N, reabrir o banco, banco corrompido, chave primária; `autorais_tela`: atualizar e reiniciar a tela não duplica | SQL direto no `app.py`: misturaria tela e persistência e só seria testável abrindo a tela |

### 8.6. Decisões da etapa 03

- **Identidade do registro = sessão/ciclo**, como no contrato. A chave primária do banco faz a
  deduplicação com `INSERT OR IGNORE`. Essa regra fica no banco, e não numa checagem em
  memória, então vale também entre reinícios da tela e entre várias abas abertas.
- **O primeiro registro prevalece.** Reler o mesmo snapshot não altera a linha gravada.
  Pelo contrato, um par sessão/ciclo é uma única aquisição, então um valor diferente para o
  mesmo par indicaria erro de quem escreveu, e não uma correção.
- **Validação estrita, como no controlador**: campos desconhecidos são recusados. A exceção
  é `comando_solicitado`, que é opcional porque o teste fornecido monta a telemetria sem ele.
- **Confirmação pela comparação de ids**: confirmado quando `ultimo_comando >= id` do
  `comando_solicitado`. Em operação normal, cada telemetria traz o comando do ciclo
  aguardando a planta e o `ultimo_comando` mostra o anterior já aceito. A tela não refaz
  nenhuma conta da política.
- **Telemetria obsoleta continua visível**, com a idade e o aviso, porque o último estado
  conhecido ajuda o operador. Os alarmes dela recebem a observação de que podem não valer mais.
- **O histórico só cresce enquanto a tela está aberta.** O Streamlit só executa o script com
  um navegador conectado, e os snapshots guardam só o estado mais recente. Por isso o
  histórico não promete ser completo (contrato, seção 6), e a tela avisa isso.
- **Uma conexão por operação**, aberta e fechada a cada chamada. Assim nada fica aberto entre
  atualizações, e não há cache de conexão preso a uma pasta antiga.
- **Ordem da consulta**: por ciclo dentro de uma sessão (um leitor lento pode registrar fora
  de ordem); sessões da que recebeu dado mais recentemente para a mais antiga.
- **O histórico acompanha a sessão atual.** A chave do seletor de sessão inclui a sessão da
  telemetria. Quando a planta reinicia, o Streamlit cria um seletor novo, que já começa na
  sessão nova; a escolha manual do operador vale até a próxima troca. Com a chave fixa, o
  Streamlit guardava a escolha anterior e os gráficos ficavam na sessão antiga (achado na
  conferência no navegador; coberto por `test_historico_segue_a_sessao_nova_da_planta`).
- **Gráficos em Vega-Lite escrito em dicionário.** O `st.line_chart` monta o gráfico pelo
  altair, que valida o esquema inteiro a cada chamada: 0,72 s dos 0,8 s de cada atualização
  (cProfile, 120 ciclos no histórico), quase o intervalo de 1 s, e as execuções se
  encavalavam. O `grafico_linha` escreve a mesma estrutura (linha, ponto mais próximo com
  dica e zoom), e a atualização caiu para 0,06 s.

### 8.6.1. Ajustes de exibição da etapa 04

- **Hora local de Brasília na tela**, decisão do Eduardo: ele queria ver na tela o horário
  do relógio dele, e o "Instante (UTC)" aparecia 3 horas adiantado. Só a exibição muda: o
  contrato, a telemetria e o banco continuam em UTC, que não depende de fuso. A conversão usa
  um deslocamento fixo de −3 h (`FUSO_EXIBICAO`), porque Brasília não tem mais horário de
  verão desde 2019, e assim a tela não depende da base de fusos do sistema. O timestamp UTC
  completo continua na legenda.
- **Confirmação do comando anterior.** No modo contínuo sai um comando por ciclo, então o
  comando mais novo da telemetria sempre está pendente. Quando o estado é "aguardando" e a
  planta já aceitou algum comando, a tela mostra também "Planta confirmou o comando anterior, #N".
- **Coluna `confirmado` no histórico** (`confirmacoes()` em `historico.py`), no lugar de
  `comando_situacao`, que é a situação no instante da emissão e por isso quase sempre
  "pendente". Para cada linha: "sim" se algum registro posterior da mesma sessão tem
  `ultimo_comando >= comando_id`, "nao" se não, "aguardando" se ainda não há registro
  posterior. A coluna é calculada na consulta e não é gravada; o banco e o CSV continuam com
  as colunas originais.
- **Tema e layout largo**: cores em `.streamlit/config.toml` (lido da pasta onde o
  `streamlit run` é executado) e `st.set_page_config(layout="wide")`, com o título
  "Supervisório Planta POO".

### 8.7. Alternativas avaliadas e não adotadas

- **`st.cache_resource` para a conexão SQLite**: a conexão ficaria presa a uma pasta e a uma
  thread, e o arquivo ficaria aberto entre testes. Abrir por operação custa pouco em SQLite local.
- **`pandas.DataFrame.to_sql`**: sem um método de inserção próprio, não faz `INSERT OR IGNORE`,
  e a deduplicação teria que ser feita antes, em memória.
- **Recarregar a página inteira com `time.sleep` + `st.rerun()` no fim do script**: redesenharia
  a página toda a cada segundo e faria o `AppTest` reexecutar o script sem parar. O
  `st.fragment(run_every=...)` atualiza só o painel.
- **Trocar a sessão do seletor por `st.session_state`** quando a sessão da planta muda: passou
  no `AppTest`, mas no navegador cada atualização automática reenviava o valor antigo do
  seletor, e a tela alternava entre as duas sessões.
