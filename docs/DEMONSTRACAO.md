# Roteiro da demonstração (10–12 minutos)

O que o enunciado pede na demonstração (seção 10) e onde cada item aparece neste roteiro:

| Item pedido | Passo |
|---|---|
| estado inicial | 2 |
| uma ação e sua confirmação | 2 |
| a mudança das próximas leituras | 2 |
| duas políticas | 2 e 4 |
| uma falha com recuperação | 3 e 4 |
| um alarme | 4 |
| histórico persistido após reiniciar a tela, e CSV com os dados consultados | 5 |
| testes de objetos pelo Make, com os nomes na saída | 6 |
| relatórios de cobertura interpretados | 7 |

Nenhum passo usa comandos pela tela: as situações são provocadas pelos terminais. A tela só
mostra o que o controlador publicou. Isso segue o enunciado, que não exige comandos manuais e
proíbe a tela de escrever na entrada da planta.

## 0. Preparação (antes da apresentação, fora do tempo)

Na raiz do repositório, no disco do Linux:

```bash
git switch main && git pull
make build
make cobertura ETAPA=03 PYTHON=.venv/bin/python   # cerca de 1 min; gera build/relatorios/
rm -rf dados                                      # começar do estado inicial da planta
```

Deixe abertos quatro terminais na raiz (T1 planta, T2 controlador, T3 tela, T4 comandos avulsos)
e o navegador pronto para `http://localhost:8501`.

## 1. Abertura — 1 min

- Cenário em uma frase: tanque com nível e temperatura, alvo de 60 % e 40 °C.
- Três processos separados, cada arquivo com um único escritor. Mostrar a tabela da seção 5 do README.

## 2. Estado inicial, ação e confirmação, política liga-desliga — 2 min

```bash
# T1
make planta PYTHON=.venv/bin/python
# T3
make supervisor PYTHON=.venv/bin/python
```

- Com só a planta e a tela rodando, a tela mostra `AQUISICAO_INDISPONIVEL`, porque ainda não existe telemetria.

```bash
# T2
./build/controlador --dados dados
```

- **Estado inicial:** nível perto de 50 % e temperatura de 25 °C, ambos abaixo da faixa.
- **Ação:** o liga-desliga pede bomba 100 % e aquecedor 100 %.
- **Confirmação:** no modo contínuo, o controlador emite um comando novo a cada ciclo. Por isso o
  comando mais novo aparece como "aguardando a planta (último aceito: #N−1)". No ciclo seguinte,
  "Último comando aceito pela planta" passa a ser esse id (`ultimo_comando` ≥ id): é a planta
  confirmando cada comando um ciclo depois. A tela mostra isso em verde ("Planta confirmou o
  comando anterior, #N−1"), e no histórico a coluna `confirmado` marca "sim" em cada linha
  confirmada. A atuação observada (esquerda) é a que a planta aplicou; a solicitada (direita) é
  o pedido novo. A hora da tela é a de Brasília; o contrato guarda UTC.
- **Mudança das próximas leituras:** o nível sobe cerca de 2 pontos por ciclo e a temperatura
  também sobe; os gráficos acompanham.
- Ao passar de 65 %, a bomba vai a 0. Dentro da faixa, ela mantém a última decisão: isso é a histerese.

## 3. Falha: o controlador para — 1,5 min

- Ctrl+C no T2.
- Depois de 3 s, a tela mostra `AQUISICAO_OBSOLETA`. Os valores continuam visíveis, mas marcados como antigos.
- Depois de 5 ciclos sem comando novo, a planta expira o comando e zera os atuadores (estado seguro).
  Isso aparece no T1.

Aproveite a parada para encher o tanque à mão até disparar o alarme. O controlador está parado,
então o `comando_planta.json` continua com um único escritor (exceção registrada no README,
seção 5):

```bash
# T4: repetir a cada ~4 s (cada comando vale 5 ciclos)
python3 tools/enviar_comando.py --dados dados --bomba 100 --aquecedor 0
```

- Acompanhe no T1 até o nível passar de 95 %. Com a bomba a 100 %, ele sobe 2 pontos por ciclo,
  então de ~65 % leva cerca de 15 s (4 comandos). Com 100 %, o alarme fica visível por uns 10 s.

## 4. Recuperação, alarme e segunda política — 2 min

```bash
# T2: o controlador volta, agora com a outra política
./build/controlador --dados dados --politica proporcional
```

- **Recuperação:** ninguém foi reiniciado. O controlador relê o estado salvo e continua os ids,
  e a tela limpa o diagnóstico na primeira telemetria válida.
- **Alarme:** com nível ≥ 90 %, a tela mostra `NIVEL_ALTO` (crítico). O alarme vem do controlador,
  pela telemetria.
- **Segunda política:** o proporcional pede bomba 0 (o erro é grande e a saída fica limitada a 0 %).
  O nível desce e o alarme some sozinho abaixo de 90 %.
- Perto do alvo, o proporcional dosa a bomba (por exemplo 53,3 % com nível em 58 %), enquanto
  o liga-desliga só usa 0 ou 100. Mostrar a diferença nos gráficos.

## 5. Histórico persistido e CSV — 1,5 min

- Ctrl+C no T3 e, em seguida, rodar de novo `make supervisor PYTHON=.venv/bin/python`.
- O histórico da sessão continua lá: ele está em `dados/historico.sqlite3`.
- A tela se atualiza a cada segundo e não duplica linhas, porque a chave é `(sessao, ciclo)`.
- Mudar "Últimos ciclos" para 20, clicar em **Exportar CSV desta consulta** e abrir o arquivo:
  ele tem exatamente as 20 linhas exibidas.

## 6. Testes pelo Make — 1,5 min

```bash
# T4 (encerre antes planta, controlador e tela com Ctrl+C)
make test ETAPA=03 PYTHON=.venv/bin/python
```

A saída lista cada caso Python pelo nome (`test_...`) e cada executável C++
(`autorais_...`); o resumo final diz "PASSOU; 12 executaveis autorais C++ e 56 casos autorais
Python". Explicar dois ou três casos, abrindo o arquivo do teste:

- `tests/cpp/autorais_politicas.cpp`: "nivel 58 deve pedir 53,3 % de bomba" (proporcional) e
  "dentro das faixas deve manter ligado" (liga-desliga). Mesma faixa de entrada, decisões diferentes.
- `tests/cpp/autorais_comandos.cpp`: "5 ciclos sem aceite expira"; e
  `autorais_controlador.cpp::testaOutraExecucaoNaoRenovaComando`: reler o mesmo ciclo não gera comando.
- `test_mesma_sessao_e_ciclo_nao_duplica` (`autorais_historico.py`): deduplicação por sessão/ciclo.

## 7. Cobertura — 1,5 min

```bash
python3 -m http.server --directory build/relatorios 8000
# abrir http://localhost:8000/cpp/index.html e http://localhost:8000/python/index.html
```

- C++: cerca de 95 % das linhas e 52 % dos ramos. Explicar que muitos ramos não cobertos são
  ramos de exceção gerados pelo compilador, e não caminhos de regra.
- Python: `diagnostico.py` e `historico.py` com 100 %. Lacunas justificadas: o
  `if __name__ == "__main__"` do `app.py` e o `KeyError` inalcançável de `Telemetria.leitura`.
- A linha TOTAL do relatório Python (98 %) soma a planta do professor. O código autoral é o
  `supervisor/`, com 99 % juntando linhas e ramos (README, seção 7).
- Cobertura mostra o que executou, não que o resultado está certo. Quem verifica o resultado
  são os testes, que foram conferidos introduzindo defeitos de propósito (registrado no AI_LOG).

## Folga — 1 min

Perguntas, ou repetir algum passo que tenha falhado.
