# Cenário do projeto — tanque com nível e temperatura

Recorte de engenharia exigido no marco de arquitetura (seção 2 do enunciado).
A dupla usa o cenário fornecido pela base, sem adaptar a planta.

## 1. Problema

Um tanque precisa manter um volume de líquido aquecido em uma faixa de operação.
O líquido é consumido continuamente e perde calor para o ambiente.
O controlador deve manter nível e temperatura dentro das faixas, sinalizar
condições anormais e detectar quando a aquisição deixa de ser confiável.

## 2. Grandezas medidas

| Tag | Tipo | Unidade | Faixa válida | Valor inicial da planta |
|---|---|---|---|---|
| `LT-01` | nível | `%` | 0 a 100 | 50 % |
| `TT-01` | temperatura | `C` | 0 a 100 | 25 °C |

Uma leitura só é aceita se tiver tag, tipo e unidade esperados, valor numérico
finito dentro da faixa válida e `status` igual a `operando`. Qualquer outra
leitura é recusada e não vira medição nova.

## 3. Atuadores

| Atuador | Faixa | Efeito por ciclo (modelo da planta) |
|---|---|---|
| `bomba` | 0 a 100 % | enche até +3,0 pontos de nível; o consumo retira 1,0 ponto |
| `aquecedor` | 0 a 100 % | aquece até +1,5 °C; perde 4 % da diferença para 20 °C |

Ruído: ±0,2 no nível e ±0,1 °C na temperatura.

Consequências do modelo, usadas para escolher os parâmetros:

- **Bomba de equilíbrio ≈ 33,3 %**: é quando 3 × b/100 = 1, ou seja, a bomba repõe o consumo.
  Com a bomba a 100 %, o nível sobe +2 por ciclo. Com a bomba desligada, desce −1 por ciclo.
- **Temperatura máxima alcançável = 57,5 °C**: é quando 1,5 = 0,04 × (T − 20).
  Nenhum alvo ou alarme pode ficar acima desse valor.
- **Aquecedor de equilíbrio a 40 °C ≈ 53,3 %**: é quando 1,5 × a/100 = 0,04 × 20.

## 4. Objetivo de controle

| Grandeza | Alvo | Faixa de operação | Justificativa |
|---|---|---|---|
| nível | 60 % | 55 a 65 % | acima do inicial (50 %), então a bomba age de forma visível; sobra margem até os alarmes |
| temperatura | 40 °C | 38 a 42 °C | sobe de forma visível a partir de 25 °C e fica longe do máximo físico de 57,5 °C |

## 5. Políticas de controle (Strategy)

As duas políticas recebem as mesmas medições validadas e devolvem os
percentuais da bomba e do aquecedor.

**Liga-desliga com histerese**
- Abaixo da faixa, o atuador vai a 100 %. Acima da faixa, vai a 0 %.
- Dentro da faixa, mantém a última decisão. Esse é o estado da política, e é ele que evita
  ficar ligando e desligando a cada oscilação do ruído.
- Exemplo com o nível: 54 % → bomba 100 %; 66 % → bomba 0 %;
  58 % → mantém o valor anterior.

**Proporcional**
- atuação = base + Kp × (alvo − medição), limitada a 0 a 100 %.
- A base é a atuação de equilíbrio (bomba 33,3 %, aquecedor 53,3 %), e Kp = 10 % por unidade de erro.
- A política não guarda estado: a mesma leitura sempre gera a mesma decisão.
- Exemplos com o nível: 50 % → 33,3 + 100 = 133,3, limitado a 100 %; 58 % → 53,3 %; 62 % → 13,3 %.

Diferença testável: se o nível está em 58 % e a bomba estava ligada, o liga-desliga
mantém 100 % e o proporcional pede 53,3 %.

## 6. Alarmes

Nos alarmes de medição, os limites são inclusivos: o valor exatamente no limite
**ativa** o alarme. Quem chega ao limite já está em condição de risco, então o alarme
deve aparecer sem esperar o valor ultrapassá-lo. Os testes cobrem o valor da fronteira
e valores logo acima e logo abaixo dela (por exemplo, 19,9 / 20,0 / 20,1).

| Código | Regra | Severidade | Motivo |
|---|---|---|---|
| `NIVEL_BAIXO` | nível ≤ 20 % | crítico | risco de a bomba trabalhar a seco |
| `NIVEL_ALTO` | nível ≥ 90 % | crítico | risco de transbordo |
| `TEMP_ALTA` | temperatura ≥ 50 °C | aviso | aquecimento excessivo; fica abaixo do máximo de 57,5 °C, então pode ser atingido |

Esses três alarmes são calculados pelo **controlador** (`AvaliadorAlarmes`, etapa 02) a
partir de uma aquisição válida e publicados na lista `alarmes` da telemetria.

Alarmes não alteram a atuação: eles informam o operador, e quem decide a atuação é a política.

### 6.1. Diagnósticos de aquisição (no supervisório, não na telemetria)

O contrato manda que, com `planta.json` ausente ou inválido, o controlador **não grave**
telemetria nova: ele informa o erro na saída de erro e retorna 1. Por isso esses
diagnósticos **não podem chegar pela lista `alarmes`**. O supervisório os calcula a partir
do que consegue ler:

| Diagnóstico | Regra | Onde é calculado | Motivo |
|---|---|---|---|
| `AQUISICAO_INDISPONIVEL` | `telemetria.json` ausente ou inválida | supervisório | sem dado confiável para mostrar |
| `AQUISICAO_OBSOLETA` | agora − `timestamp` da telemetria > 3 s | supervisório | dado antigo não representa a planta; acontece quando a planta para ou quando o controlador recusa aquisições inválidas e mantém a telemetria anterior |

O limite de obsolescência é estrito (> 3 s), diferente dos alarmes de medição: com
3 s exatos ainda se toleram até 2 ciclos perdidos.

### 6.2. Aquisição obsoleta no controlador (decidido na etapa 02)

Quando o controlador lê um ciclo **inédito** cujo `timestamp` já tem **mais de 3 s**
(por exemplo, um `planta.json` que ficou de uma execução anterior da planta), ele:

- **publica a telemetria** normalmente, porque o dado é válido e o supervisório mostra a idade;
- **não emite comando**: uma decisão sobre um nível que não representa mais o tanque
  poderia ser aplicada quando a planta voltar;
- informa o motivo na saída de erro e retorna 0, porque a aquisição não é inválida, só velha;
- guarda o par sessão/ciclo como processado, para não reavaliar o mesmo arquivo.

Sem comando novo, a planta vai sozinha para o estado seguro (atuadores zerados) depois
de 5 ciclos. Por isso essa escolha é a de menor risco. O limite é o mesmo do supervisório
(estrito, > 3 s), e a idade é medida com o relógio do controlador. Isso só vale porque
planta e controlador rodam na mesma máquina. Um timestamp no futuro (relógio adiantado)
é tratado como idade zero.

Alarme descartado: um `TEMP_BAIXA` (por exemplo, abaixo de 30 °C) foi avaliado e retirado.
A planta parte de 25 °C, então ele dispararia em toda partida normal, sem indicar
falha. Um alarme assim leva o operador a ignorar os alarmes (fadiga de alarmes).
Os três alarmes de medição acima já atendem ao mínimo exigido.

## 7. Estados do controlador

| Estado | Quando acontece | O que faz |
|---|---|---|
| aguardando aquisição | ainda não existe `planta.json` válido, ou ele está inválido | não grava telemetria nem comando; informa o erro na saída de erro e retorna 1 (`--uma-vez`) ou tenta de novo (modo contínuo) |
| operando | aquisição nova e válida | aplica a política e emite um comando por ciclo |
| aguardando confirmação | comando emitido, mas `ultimo_comando` ainda é menor que o id | acompanha o id pendente; a telemetria mostra `comando_solicitado` com situação `pendente` |
| comando expirado | a planta informa `comando_expirado` para o último id aceito, ou o comando ficou pendente por 5 ciclos | marca o comando como `expirado` (visível na telemetria) e, com dado novo, emite o próximo id |
| aquisição repetida | mesmo par sessão/ciclo já processado | não emite comando novo |
| aquisição obsoleta | ciclo inédito com `timestamp` mais velho que 3 s | publica a telemetria, não emite comando e avisa na saída de erro (seção 6.2) |
| nova sessão | `sessao` diferente da anterior | descarta o ciclo e os ids antigos e recomeça o acompanhamento |

## 8. Prazos

| Parâmetro | Valor | Observação |
|---|---|---|
| intervalo da planta | 1 s por ciclo | padrão do simulador |
| expiração do comando | 5 ciclos | padrão da planta (`--timeout-comando`); conta ciclos |
| dado obsoleto | 3 s | conta tempo; o supervisório usa para o diagnóstico (seção 6.1) e o controlador para não emitir comando (seção 6.2); avisa antes de a planta zerar os atuadores por expiração (≈5 s) |

## 9. Limites da simulação

- A dinâmica é didática e não foi calibrada fisicamente. As unidades são percentuais
  e graus Celsius simbólicos.
- O estado seguro é zerar os atuadores. Em uma planta real, ele dependeria do equipamento.
- Os snapshots guardam só o estado mais recente. Um leitor lento pode perder ciclos,
  então o histórico não promete ser completo.
- A semente fixa reproduz as medições, mas a sessão e o timestamp mudam a cada execução.
