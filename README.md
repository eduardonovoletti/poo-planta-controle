# Planta, controlador e supervisório — projeto da dupla

> **Em andamento.** Esta seção é da dupla e cresce a cada etapa; o README final
> (cenário, compilação, execução dos três processos, parâmetros, padrões, persistência,
> divisão de trabalho e limitações) será completado na etapa 04. O guia original do
> starter continua abaixo, a partir de "Starter de POO".

| Documento | Conteúdo |
|---|---|
| [docs/CENARIO.md](docs/CENARIO.md) | grandezas, alvos, políticas, alarmes, diagnósticos, prazos e limites da simulação |
| [docs/ARQUITETURA.md](docs/ARQUITETURA.md) | classes, UML, fluxo do ciclo, padrões e decisões |
| [docs/PASSAGEM_ETAPA_02.md](docs/PASSAGEM_ETAPA_02.md) | o que existe e o que falta para a etapa 02 |
| [docs/PROCESSO.md](docs/PROCESSO.md) | passo a passo do processo: origem do repositório, rotina de cada etapa e linha do tempo |
| [AI_LOG.md](AI_LOG.md) | registro de uso de IA |

Situação: etapas 00 e 01 integradas na `main`. Etapa 02 implementada na branch
`projeto/02-controle`: `make test ETAPA=02` passa com os 17 testes do professor e
12 executáveis autorais C++. Falta a revisão da PR.

## Matriz de testes autorais

Tipo de caso: **C** = comum, **F** = fronteira, **X** = falha.
Os testes ficam em `tests/cpp/autorais_<arquivo>.cpp`; a coluna "Teste" indica
`<arquivo>::<função>`. Todos rodam com `make test`.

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

Os números de requisito se referem à seção 4 do enunciado: 1 processos e CLI; 2 grandezas e
atuadores; 3 interface de política e duas estratégias; 4 padrões (Strategy, Command,
Repository); 5 contrato e confirmação; 6 falhas, repetição, reinício e dados antigos;
7 alarmes; 8 tela (a confirmação que o supervisório vai mostrar). Os testes foram conferidos provocando defeitos de propósito e observando a falha.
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
