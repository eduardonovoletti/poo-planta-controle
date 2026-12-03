# Registro de uso de IA da equipe

O código inicial fornecido pelo docente é identificado pelo primeiro commit.
Registre abaixo o uso de IA nas alterações da equipe; se não houve, registre isso.

| Data e ferramenta | Pedido | Aceito | Rejeitado | Justificativa técnica e validação |
|---|---|---|---|---|
| 03/12/2026, Claude Code (Claude Opus 5.5) | Preparar o ambiente WSL, clonar o fork e rodar a etapa 00 | Instalação de make, g++, lcov, gcovr e venv; branch `projeto/00-ambiente`; remoção do remote `upstream` criado automaticamente pelo `gh` | — | O enunciado exige somente `origin`. Validado com `git remote -v` e `make test ETAPA=00` (12 testes OK) |
| 03/12/2026, Claude Code (Claude Opus 5.5) | Explicar o contrato e fazer perguntas sobre ele | Identidade da aquisição por sessão/ciclo; timestamp usado só para medir a idade | Minha resposta inicial (comparar pelo timestamp) | O contrato avisa que vários ciclos podem compartilhar o mesmo segundo |
| 03/12/2026, Claude Code (Claude Opus 5.5) | Escrever o `docs/CENARIO.md` (commit 0a3b73f) | Alvos 60 % e 40 °C, obsolescência de 3 s, políticas liga-desliga e proporcional | Alvos de 55 °C e de 80 % sugeridos como opção | Escolhas conferidas pelas contas do modelo: bomba de equilíbrio 33,3 %, temperatura máxima 57,5 °C |
| 03/12/2026, Claude Code (Claude Opus 5.5) | Revisar os alarmes (commit 014d8c9) | Limites inclusivos (≤ 20, ≥ 90, ≥ 50), decisão minha | Alarme `TEMP_BAIXA` sugerido pela IA; questionei e retiramos | Ele dispararia em toda partida (25 °C) sem indicar falha e não altera o controle; o mínimo de dois alarmes já é atendido |
| 03/12/2026, Claude Code (Claude Opus 5.5) | Propor a arquitetura C++ e o UML (commit 9a3eb94) | Strategy nas políticas, Command nos comandos, Repository no estado, `RegraLimite` para os alarmes | Observer para os alarmes (sugestão minha); ficou registrado como alternativa | Os vários alarmes são várias regras com um único consumidor, a telemetria, então o Observer não resolveria nenhum problema. Validado discutindo a responsabilidade de cada classe |
