"""Tela do supervisório (AppTest, sem navegador): apresentação, diagnósticos e histórico."""

from contextlib import closing
from pathlib import Path
import sqlite3
import tempfile
import unittest

from apoio_supervisor import (
    abrir_tela, documento, documento_recente, executar, gravar_telemetria, instante_relativo, textos,
)
from supervisor.historico import ARQUIVO_HISTORICO, RepositorioHistorico


def tabela(tela, coluna):
    """Primeiro dataframe da tela que tem a coluna pedida."""
    for elemento in tela.dataframe:
        if coluna in elemento.value.columns:
            return elemento.value
    raise AssertionError(f"nenhuma tabela com a coluna {coluna}")


def metricas(tela):
    return [(m.label, m.value) for m in tela.metric]


class TestTela(unittest.TestCase):
    def setUp(self):
        self._pasta = tempfile.TemporaryDirectory()
        self.dados = Path(self._pasta.name)

    def tearDown(self):
        self._pasta.cleanup()

    def test_mostra_leituras_unidades_atuacao_e_confirmacao(self):
        gravar_telemetria(self.dados, documento_recente(ultimo_comando=3))
        tela = abrir_tela(self.dados)
        self.assertFalse(tela.exception)
        leituras = tabela(tela, "Tag")
        self.assertEqual(leituras.to_dict("records"), [
            {"Tag": "LT-01", "Tipo": "nivel", "Valor": 48.5, "Unidade": "%", "Status": "operando"},
            {"Tag": "TT-01", "Tipo": "temperatura", "Valor": 26.2, "Unidade": "C", "Status": "operando"},
        ])
        # Atuação observada (75/20) e solicitada (100/0) aparecem separadas.
        self.assertEqual(metricas(tela)[4:], [("Bomba", "75.0 %"), ("Aquecedor", "20.0 %"),
                                              ("Bomba", "100.0 %"), ("Aquecedor", "0.0 %")])
        self.assertEqual(textos(tela.success)[0], "Planta confirmou o comando #3.")
        self.assertEqual(dict(metricas(tela))["Ciclo"], "3")
        self.assertEqual(dict(metricas(tela))["Idade"], "0.0 s")
        self.assertFalse(tela.warning, "dado recente nao deve gerar aviso")

    def test_comando_aguardando_confirmacao(self):
        gravar_telemetria(self.dados, documento_recente(ultimo_comando=2))
        tela = abrir_tela(self.dados)
        self.assertIn("Comando #3 aguardando a planta (último aceito: #2).", textos(tela.info))
        # O comando novo está pendente, mas a confirmação do anterior já chegou.
        self.assertIn("Planta confirmou o comando anterior, #2. Cada comando é confirmado no ciclo seguinte.",
                      textos(tela.success))

    def test_primeiro_comando_sem_anterior_confirmado(self):
        gravar_telemetria(self.dados, documento_recente(ultimo_comando=0))
        tela = abrir_tela(self.dados)
        self.assertIn("Comando #3 aguardando a planta (último aceito: #0).", textos(tela.info))
        self.assertFalse(any("anterior" in texto for texto in textos(tela.success)))

    def test_hora_local_de_brasilia(self):
        # O contrato traz UTC; a tela mostra 3 h a menos, inclusive virando o dia.
        for instante, esperado in (("2026-12-07T12:00:00Z", "09:00:00"), ("2026-12-07T01:30:00Z", "22:30:00")):
            gravar_telemetria(self.dados, documento(timestamp=instante))
            tela = abrir_tela(self.dados)
            self.assertEqual(dict(metricas(tela))["Hora local (Brasília)"], esperado)
            self.assertTrue(any(instante.replace("Z", "+00:00") in texto for texto in textos(tela.caption)))

    def test_historico_mostra_confirmacao_pelos_ciclos_seguintes(self):
        for ciclo in (1, 2, 3):
            comando = {"id": ciclo, "ciclo_emissao": ciclo, "atuadores": {"bomba": 100.0, "aquecedor": 0.0},
                       "situacao": "pendente"}
            gravar_telemetria(self.dados, documento_recente(ciclo=ciclo, ultimo_comando=ciclo - 1,
                                                            comando_solicitado=comando))
            tela = abrir_tela(self.dados)
        historico = tabela(tela, "ciclo")
        self.assertEqual(historico["confirmado"].tolist(), ["sim", "sim", "aguardando"])
        self.assertNotIn("comando_situacao", historico.columns)

    def test_comando_expirado_e_avisado(self):
        expirado = {"id": 3, "ciclo_emissao": 3, "atuadores": {"bomba": 100.0, "aquecedor": 0.0},
                    "situacao": "expirado"}
        gravar_telemetria(self.dados, documento_recente(ultimo_comando=3, motivo_seguro="comando_expirado",
                                                        comando_solicitado=expirado))
        avisos = textos(abrir_tela(self.dados).warning)
        self.assertIn("Comando #3 expirou sem um comando novo aceito; a planta zera os atuadores.", avisos)
        self.assertIn("Planta em estado seguro (atuadores zerados): `comando_expirado`", avisos)

    def test_alarmes_aparecem_com_severidade(self):
        alarmes = [{"codigo": "NIVEL_BAIXO", "mensagem": "Nivel abaixo da faixa", "severidade": "critico"},
                   {"codigo": "TEMP_ALTA", "mensagem": "Temperatura alta", "severidade": "aviso"}]
        gravar_telemetria(self.dados, documento_recente(alarmes=alarmes))
        tela = abrir_tela(self.dados)
        self.assertIn("**NIVEL_BAIXO** (critico): Nivel abaixo da faixa", textos(tela.error))
        self.assertIn("**TEMP_ALTA** (aviso): Temperatura alta", textos(tela.warning))
        self.assertNotIn("Nenhum alarme ativo.", textos(tela.success))

    def test_sem_alarmes(self):
        gravar_telemetria(self.dados, documento_recente())
        self.assertIn("Nenhum alarme ativo.", textos(abrir_tela(self.dados).success))

    def test_telemetria_antiga_gera_aquisicao_obsoleta(self):
        gravar_telemetria(self.dados, documento(timestamp=instante_relativo(-30)))
        tela = abrir_tela(self.dados)
        avisos = textos(tela.warning)
        self.assertTrue(any(aviso.startswith("**AQUISICAO_OBSOLETA**") for aviso in avisos), avisos)
        # Os dados continuam visíveis, com a idade, mas marcados como antigos.
        self.assertEqual(tabela(tela, "Tag")["Valor"].tolist(), [48.5, 26.2])
        idade = float(dict(metricas(tela))["Idade"].split()[0])
        self.assertGreaterEqual(idade, 30.0)

    def test_estado_seguro_da_planta_e_avisado(self):
        gravar_telemetria(self.dados, documento_recente(motivo_seguro="sem_arquivo",
                                                        erro_comando="arquivo de comando ausente"))
        tela = abrir_tela(self.dados)
        self.assertIn("Planta em estado seguro (atuadores zerados): `sem_arquivo`", textos(tela.warning))

    def test_telemetria_invalida_mostra_indisponivel_e_preserva_historico(self):
        gravar_telemetria(self.dados, documento_recente(ciclo=7))
        abrir_tela(self.dados)
        for conteudo in ("{", '{"versao": 1}'):
            (self.dados / "telemetria.json").write_text(conteudo, encoding="utf-8")
            tela = abrir_tela(self.dados)
            self.assertFalse(tela.exception)
            self.assertTrue(textos(tela.error)[0].startswith("**AQUISICAO_INDISPONIVEL**"))
            self.assertFalse(tela.metric, "sem telemetria valida nao ha leitura atual")
            # A aquisição anterior continua no histórico e não vira leitura nova.
            self.assertEqual(tabela(tela, "ciclo")["ciclo"].tolist(), [7])
        self.assertEqual(RepositorioHistorico(self.dados / ARQUIVO_HISTORICO).contar(), 1)

    def test_atualizar_a_tela_nao_duplica_registros(self):
        gravar_telemetria(self.dados, documento_recente(ciclo=1))
        tela = abrir_tela(self.dados)
        for _ in range(3):
            executar(tela, self.dados)
            self.assertEqual(tabela(tela, "ciclo")["ciclo"].tolist(), [1])
        tela = abrir_tela(self.dados)  # tela reiniciada
        self.assertEqual(RepositorioHistorico(self.dados / ARQUIVO_HISTORICO).contar(), 1)
        self.assertEqual(tabela(tela, "ciclo")["ciclo"].tolist(), [1])

    def test_historico_graficos_e_exportacao(self):
        for ciclo, nivel in ((1, 50.0), (2, 52.0), (3, 54.0)):
            leituras = [{"tag": "LT-01", "tipo": "nivel", "valor": nivel, "unidade": "%", "status": "operando"},
                        {"tag": "TT-01", "tipo": "temperatura", "valor": 25.0 + ciclo, "unidade": "C",
                         "status": "operando"}]
            gravar_telemetria(self.dados, documento_recente(ciclo=ciclo, leituras=leituras))
            tela = abrir_tela(self.dados)
        historico = tabela(tela, "ciclo")
        self.assertEqual(historico["ciclo"].tolist(), [1, 2, 3])
        self.assertEqual(historico["nivel"].tolist(), [50.0, 52.0, 54.0])
        self.assertEqual(historico["temperatura"].tolist(), [26.0, 27.0, 28.0])
        graficos = tela.get("vega_lite_chart")
        self.assertEqual(len(graficos), 2, "um grafico para cada grandeza")
        self.assertIn('"nivel"', graficos[0].proto.spec)
        self.assertIn('"temperatura"', graficos[1].proto.spec)
        [botao] = tela.get("download_button")
        self.assertEqual(botao.proto.label, "Exportar CSV desta consulta")

    def test_consulta_por_sessao_e_quantidade(self):
        for sessao, ciclos in (("antiga", (1, 2, 3)), ("nova", (1, 2))):
            for ciclo in ciclos:
                gravar_telemetria(self.dados, documento_recente(sessao=sessao, ciclo=ciclo))
                tela = abrir_tela(self.dados)
        # A sessão atual (da telemetria) vem selecionada.
        self.assertEqual(tela.selectbox[0].value, "nova")
        self.assertEqual(tela.selectbox[0].options, ["nova", "antiga"])
        self.assertEqual(tabela(tela, "ciclo")["ciclo"].tolist(), [1, 2])
        tela.selectbox[0].select("antiga")
        executar(tela, self.dados)
        self.assertEqual(tabela(tela, "ciclo")["ciclo"].tolist(), [1, 2, 3])
        tela.number_input[0].set_value(2)
        executar(tela, self.dados)
        self.assertEqual(tabela(tela, "ciclo")["ciclo"].tolist(), [2, 3])

    def test_historico_segue_a_sessao_nova_da_planta(self):
        # A mesma tela aberta (mesmo estado dos widgets) enquanto a planta reinicia.
        gravar_telemetria(self.dados, documento_recente(sessao="primeira", ciclo=1))
        tela = abrir_tela(self.dados)
        self.assertEqual(tela.selectbox[0].value, "primeira")
        gravar_telemetria(self.dados, documento_recente(sessao="segunda", ciclo=1))
        executar(tela, self.dados)
        self.assertEqual(tela.selectbox[0].value, "segunda")
        self.assertEqual(tabela(tela, "ciclo")["sessao"].tolist(), ["segunda"])
        # A escolha manual do operador vale enquanto a sessão da planta não muda.
        tela.selectbox[0].select("primeira")
        executar(tela, self.dados)
        gravar_telemetria(self.dados, documento_recente(sessao="segunda", ciclo=2))
        executar(tela, self.dados)
        self.assertEqual(tela.selectbox[0].value, "primeira")
        self.assertEqual(tabela(tela, "ciclo")["sessao"].tolist(), ["primeira"])
        gravar_telemetria(self.dados, documento_recente(sessao="terceira", ciclo=1))
        executar(tela, self.dados)
        self.assertEqual(tela.selectbox[0].value, "terceira")

    def test_historico_corrompido_nao_derruba_a_tela(self):
        gravar_telemetria(self.dados, documento_recente())
        (self.dados / ARQUIVO_HISTORICO).write_bytes(b"nao e banco" * 200)
        tela = abrir_tela(self.dados)
        self.assertFalse(tela.exception)
        self.assertTrue(any(erro.startswith("Histórico indisponível") for erro in textos(tela.error)))
        self.assertEqual(tabela(tela, "Tag")["Valor"].tolist(), [48.5, 26.2])

    def test_historico_de_outro_esquema_mostra_erros_sem_cair(self):
        # Um banco que abre, mas com a tabela de outra versão: gravar e consultar falham.
        with closing(sqlite3.connect(self.dados / ARQUIVO_HISTORICO)) as conexao, conexao:
            conexao.execute("CREATE TABLE aquisicoes (sessao TEXT, ciclo INTEGER)")
            conexao.execute("INSERT INTO aquisicoes VALUES ('antiga', 1)")
        gravar_telemetria(self.dados, documento_recente())
        tela = abrir_tela(self.dados)
        self.assertFalse(tela.exception)
        erros = textos(tela.error)
        self.assertTrue(any(erro.startswith("Falha ao registrar no histórico") for erro in erros), erros)
        self.assertTrue(any(erro.startswith("Falha ao consultar o histórico") for erro in erros), erros)
        self.assertEqual(tabela(tela, "Tag")["Valor"].tolist(), [48.5, 26.2])


if __name__ == "__main__":
    unittest.main()
