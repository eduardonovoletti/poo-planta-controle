"""Tela do supervisório: apresenta a telemetria do controlador e registra o histórico.

A tela só lê telemetria.json e só escreve no seu histórico SQLite. Ela não lê
planta.json, não grava comandos e não recalcula a política de controle.
"""

from datetime import datetime, timedelta, timezone
import os
from pathlib import Path
import sys

import pandas as pd
import streamlit as st

RAIZ = Path(__file__).resolve().parents[1]
if str(RAIZ) not in sys.path:
    sys.path.insert(0, str(RAIZ))

from supervisor.diagnostico import MonitorAquisicao  # noqa: E402
from supervisor.historico import (  # noqa: E402
    ARQUIVO_HISTORICO, COLUNAS, ErroHistorico, RepositorioHistorico, confirmacoes, exportar_csv,
)
from supervisor.telemetria import ErroTelemetria, LeitorTelemetria  # noqa: E402

ARQUIVO_TELEMETRIA = "telemetria.json"
INTERVALO_ATUALIZACAO_S = 1
ULTIMOS_PADRAO = 300
# O contrato guarda o instante em UTC; a tela só converte para mostrar ao operador.
# Brasília é UTC−3 o ano todo (o horário de verão acabou em 2019), então um
# deslocamento fixo basta e não depende da base de fusos do sistema.
FUSO_EXIBICAO = timezone(timedelta(hours=-3), "Brasília")


def mostrar_diagnostico(diagnostico):
    texto = f"**{diagnostico.codigo}**: {diagnostico.mensagem}"
    (st.error if diagnostico.severidade == "critico" else st.warning)(texto)


def mostrar_aquisicao(telemetria, agora, monitor):
    st.subheader("Aquisição")
    st.caption(f"Origem: `{ARQUIVO_TELEMETRIA}` publicada pelo controlador. "
               f"Dado obsoleto acima de {monitor.limite:g} s.")
    colunas = st.columns(4)
    colunas[0].metric("Sessão", telemetria.sessao[:8])
    colunas[1].metric("Ciclo", telemetria.ciclo)
    colunas[2].metric("Hora local (Brasília)", telemetria.timestamp.astimezone(FUSO_EXIBICAO).strftime("%H:%M:%S"))
    colunas[3].metric("Idade", f"{telemetria.idade(agora):.1f} s")
    st.caption(f"Sessão completa: `{telemetria.sessao}` · timestamp do contrato (UTC) "
               f"`{telemetria.timestamp.isoformat()}`")

    st.subheader("Leituras")
    st.dataframe(pd.DataFrame(
        [{"Tag": leitura.tag, "Tipo": leitura.tipo, "Valor": leitura.valor,
          "Unidade": leitura.unidade, "Status": leitura.status} for leitura in telemetria.leituras]),
        hide_index=True)


def mostrar_atuacao(telemetria):
    st.subheader("Atuação")
    observada, solicitada = st.columns(2)
    with observada:
        st.markdown("**Observada na planta** (aplicada neste ciclo)")
        st.metric("Bomba", f"{telemetria.atuadores.bomba:.1f} %")
        st.metric("Aquecedor", f"{telemetria.atuadores.aquecedor:.1f} %")
        st.caption(f"Último comando aceito pela planta: #{telemetria.ultimo_comando}")
    with solicitada:
        comando = telemetria.comando_solicitado
        st.markdown("**Solicitada pelo controlador**")
        if comando is None:
            st.caption("Sem comando publicado na telemetria.")
        else:
            st.metric("Bomba", f"{comando.atuadores.bomba:.1f} %")
            st.metric("Aquecedor", f"{comando.atuadores.aquecedor:.1f} %")
            st.caption(f"Comando #{comando.id}, emitido no ciclo {comando.ciclo_emissao}, "
                       f"situação no controlador: {comando.situacao}")
    confirmacao = telemetria.confirmacao()
    if confirmacao.estado == "confirmado":
        st.success(confirmacao.texto)
    elif confirmacao.estado == "expirado":
        st.warning(confirmacao.texto)
    else:
        if confirmacao.estado == "aguardando" and telemetria.ultimo_comando > 0:
            # No modo contínuo sai um comando por ciclo, então o mais novo sempre está
            # aguardando; a confirmação que já chegou é a do comando anterior.
            st.success(f"Planta confirmou o comando anterior, #{telemetria.ultimo_comando}. "
                       "Cada comando é confirmado no ciclo seguinte.")
        st.info(confirmacao.texto)
    if telemetria.motivo_seguro not in (None, "sem_comando"):
        st.warning(f"Planta em estado seguro (atuadores zerados): `{telemetria.motivo_seguro}`")
    if telemetria.erro_comando:
        st.caption(f"Último erro de comando informado pela planta: {telemetria.erro_comando}")


def mostrar_alarmes(telemetria, obsoleta):
    st.subheader("Alarmes")
    if obsoleta:
        st.caption("Alarmes da última aquisição recebida; podem não valer mais.")
    if not telemetria.alarmes:
        st.success("Nenhum alarme ativo.")
    for alarme in telemetria.alarmes:
        texto = f"**{alarme.codigo}** ({alarme.severidade}): {alarme.mensagem}"
        (st.error if alarme.severidade == "critico" else st.warning)(texto)


def grafico_linha(campo):
    """Especificação Vega-Lite de uma grandeza ao longo dos ciclos.

    É a mesma estrutura que o st.line_chart gera (linha, ponto mais próximo do mouse
    com dica e zoom), escrita direto em dicionário. O st.line_chart monta o gráfico
    pelo altair, que valida o esquema inteiro a cada chamada: os dois gráficos levavam
    quase 1 s por atualização, o mesmo tempo do intervalo da tela.
    """
    return {
        "height": 220,
        "encoding": {
            "x": {"field": "ciclo", "type": "quantitative", "title": "ciclo",
                  "axis": {"grid": False, "tickMinStep": 1}},
            "y": {"field": campo, "type": "quantitative", "title": campo},
            "tooltip": [{"field": "ciclo", "type": "quantitative"},
                        {"field": campo, "type": "quantitative"}],
        },
        "params": [
            {"name": "mais_proximo", "views": ["pontos"],
             "select": {"type": "point", "fields": ["ciclo"], "nearest": True,
                        "on": "mousemove", "clear": "mouseleave"}},
            {"name": "zoom", "views": ["linha"], "bind": "scales",
             "select": {"type": "interval", "encodings": ["x", "y"]}},
        ],
        "layer": [
            {"name": "linha", "mark": {"type": "line"}},
            {"name": "pontos", "mark": {"type": "point", "opacity": 0}},
            {"mark": {"type": "point", "filled": True, "size": 65},
             "transform": [{"filter": {"param": "mais_proximo", "empty": False}}]},
        ],
    }


def mostrar_historico(repositorio, sessao_atual):
    st.subheader("Histórico")
    sessoes = repositorio.sessoes()
    if not sessoes:
        st.info("Nenhuma aquisição registrada ainda.")
        return
    indice = sessoes.index(sessao_atual) if sessao_atual in sessoes else 0
    filtro, quantidade = st.columns([3, 1])
    # A chave do seletor inclui a sessão atual. Com chave fixa o Streamlit mantém a
    # escolha anterior quando a planta reinicia, e trocar o valor por session_state
    # disputa com o valor que o navegador reenvia a cada atualização automática.
    # Assim o seletor nasce na sessão nova, e a escolha manual vale até a próxima troca.
    sessao = filtro.selectbox("Sessão", sessoes, index=indice, key=f"sessao_historico:{sessao_atual}")
    ultimos = quantidade.number_input("Últimos ciclos", min_value=1, max_value=100000,
                                      value=ULTIMOS_PADRAO, step=50, key="ultimos_historico")
    registros = repositorio.consultar(sessao=sessao, ultimos=int(ultimos))
    tabela = pd.DataFrame(registros, columns=COLUNAS)
    # Na tabela, a situação gravada na emissão (sempre "pendente") dá lugar à confirmação
    # calculada pelos ciclos seguintes. O CSV continua com as colunas gravadas no banco.
    tabela = tabela.drop(columns="comando_situacao")
    tabela.insert(tabela.columns.get_loc("comando_id") + 1, "confirmado", confirmacoes(registros))
    st.caption(f"{len(registros)} de {repositorio.contar(sessao)} aquisições registradas nesta sessão. "
               "Os snapshots guardam só o estado mais recente: ciclos podem faltar se a tela "
               "não estiver aberta ou atualizar mais devagar que a planta.")
    grafico_nivel, grafico_temperatura = st.columns(2)
    with grafico_nivel:
        st.markdown("**Nível LT-01 (%)**")
        st.vega_lite_chart(tabela, grafico_linha("nivel"), width="stretch")
    with grafico_temperatura:
        st.markdown("**Temperatura TT-01 (C)**")
        st.vega_lite_chart(tabela, grafico_linha("temperatura"), width="stretch")
    st.dataframe(tabela, hide_index=True)
    st.download_button("Exportar CSV desta consulta", exportar_csv(registros),
                       file_name=f"historico_{sessao}.csv", mime="text/csv")


def painel(dados: Path):
    agora = datetime.now(timezone.utc)
    monitor = MonitorAquisicao()
    try:
        telemetria = LeitorTelemetria.ler(dados / ARQUIVO_TELEMETRIA)
    except ErroTelemetria as erro:
        telemetria = None
        mostrar_diagnostico(MonitorAquisicao.indisponivel(erro))

    try:
        repositorio = RepositorioHistorico(dados / ARQUIVO_HISTORICO)
    except ErroHistorico as erro:
        repositorio = None
        st.error(f"Histórico indisponível: {erro}")

    if telemetria is not None:
        obsoleta = monitor.obsoleta(telemetria, agora)
        diagnostico = monitor.avaliar(telemetria, agora)
        if diagnostico is not None:
            mostrar_diagnostico(diagnostico)
        if repositorio is not None:
            try:
                repositorio.registrar(telemetria)
            except ErroHistorico as erro:
                st.error(f"Falha ao registrar no histórico: {erro}")
        mostrar_aquisicao(telemetria, agora, monitor)
        mostrar_atuacao(telemetria)
        mostrar_alarmes(telemetria, obsoleta)

    if repositorio is not None:
        try:
            mostrar_historico(repositorio, None if telemetria is None else telemetria.sessao)
        except ErroHistorico as erro:
            st.error(f"Falha ao consultar o histórico: {erro}")


def main():
    # Precisa ser o primeiro comando do Streamlit no script. O layout largo usa a largura
    # toda da janela, então os dois gráficos lado a lado ficam maiores.
    st.set_page_config(page_title="Supervisório Planta POO", page_icon="🏭", layout="wide")
    dados = Path(os.environ.get("POO_DADOS", "dados"))
    st.title("Supervisório Planta POO")
    st.caption(f"Diretório de integração: {dados}")
    automatico = st.toggle(f"Atualizar a cada {INTERVALO_ATUALIZACAO_S} s", value=True)
    # Cada atualização relê a telemetria e tenta registrar; a chave sessão/ciclo
    # do histórico impede que isso duplique linhas.
    st.fragment(painel, run_every=INTERVALO_ATUALIZACAO_S if automatico else None)(dados)


if __name__ == "__main__":
    main()
