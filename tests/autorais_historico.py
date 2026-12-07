"""RepositorioHistorico (SQLite) e exportar_csv: deduplicação por sessão/ciclo e consulta."""

import csv
import io
from pathlib import Path
from contextlib import closing
import sqlite3
import tempfile
import unittest

from apoio_supervisor import documento
from supervisor.historico import (
    COLUNAS, ErroHistorico, RegistroHistorico, RepositorioHistorico, confirmacoes, exportar_csv,
)
from supervisor.telemetria import LeitorTelemetria


def telemetria(sessao="s1", ciclo=1, nivel=50.0, **alteracoes):
    leituras = [{"tag": "LT-01", "tipo": "nivel", "valor": nivel, "unidade": "%", "status": "operando"},
                {"tag": "TT-01", "tipo": "temperatura", "valor": 25.0, "unidade": "C", "status": "operando"}]
    return LeitorTelemetria.converter(documento(sessao=sessao, ciclo=ciclo, leituras=leituras, **alteracoes))


class TestRepositorioHistorico(unittest.TestCase):
    def setUp(self):
        self._pasta = tempfile.TemporaryDirectory()
        self.caminho = Path(self._pasta.name) / "historico.sqlite3"
        self.repositorio = RepositorioHistorico(self.caminho)

    def tearDown(self):
        self._pasta.cleanup()

    def test_registro_guarda_os_campos_da_telemetria(self):
        alarmes = [{"codigo": "NIVEL_BAIXO", "mensagem": "m", "severidade": "critico"},
                   {"codigo": "TEMP_ALTA", "mensagem": "m", "severidade": "aviso"}]
        self.assertTrue(self.repositorio.registrar(telemetria(ciclo=3, nivel=15.0, alarmes=alarmes)))
        [registro] = self.repositorio.consultar()
        self.assertEqual(registro, RegistroHistorico(
            sessao="s1", ciclo=3, timestamp="2026-12-07T12:00:00Z", nivel=15.0, temperatura=25.0,
            bomba=75.0, aquecedor=20.0, ultimo_comando=2, comando_id=3, comando_situacao="pendente",
            alarmes="NIVEL_BAIXO;TEMP_ALTA"))

    def test_sem_comando_e_sem_alarme(self):
        self.repositorio.registrar(telemetria(comando_solicitado=None))
        [registro] = self.repositorio.consultar()
        self.assertEqual((registro.comando_id, registro.comando_situacao, registro.alarmes), (None, None, ""))

    def test_mesma_sessao_e_ciclo_nao_duplica(self):
        self.assertTrue(self.repositorio.registrar(telemetria(ciclo=1)))
        for _ in range(5):  # cada atualização da tela relê o mesmo snapshot
            self.assertFalse(self.repositorio.registrar(telemetria(ciclo=1)))
        self.assertEqual(self.repositorio.contar(), 1)
        # O primeiro registro prevalece mesmo que o snapshot relido traga outro valor.
        self.assertFalse(self.repositorio.registrar(telemetria(ciclo=1, nivel=99.0)))
        self.assertEqual(self.repositorio.consultar()[0].nivel, 50.0)

    def test_ciclo_novo_e_sessao_nova_sao_registrados(self):
        self.repositorio.registrar(telemetria("s1", 1))
        self.assertTrue(self.repositorio.registrar(telemetria("s1", 2)))
        # Reinício da planta: ciclo 1 de novo, mas em outra sessão é outra aquisição.
        self.assertTrue(self.repositorio.registrar(telemetria("s2", 1)))
        self.assertEqual(self.repositorio.contar(), 3)
        self.assertEqual((self.repositorio.contar("s1"), self.repositorio.contar("s2")), (2, 1))

    def test_consulta_por_sessao_em_ordem_de_ciclo(self):
        for ciclo in (3, 1, 2):  # leitor lento pode registrar fora de ordem
            self.repositorio.registrar(telemetria("s1", ciclo, nivel=40.0 + ciclo))
        self.repositorio.registrar(telemetria("s2", 1))
        registros = self.repositorio.consultar(sessao="s1")
        self.assertEqual([r.ciclo for r in registros], [1, 2, 3])
        self.assertEqual([r.nivel for r in registros], [41.0, 42.0, 43.0])
        self.assertEqual(self.repositorio.consultar(sessao="inexistente"), [])

    def test_ultimos_limita_aos_mais_recentes(self):
        for ciclo in range(1, 6):
            self.repositorio.registrar(telemetria("s1", ciclo))
        self.assertEqual([r.ciclo for r in self.repositorio.consultar("s1", ultimos=2)], [4, 5])
        self.assertEqual([r.ciclo for r in self.repositorio.consultar("s1", ultimos=1)], [5])
        self.assertEqual(len(self.repositorio.consultar("s1", ultimos=5)), 5)
        self.assertEqual(len(self.repositorio.consultar("s1", ultimos=50)), 5)
        for invalido in (0, -1, 2.0, True):
            with self.subTest(ultimos=invalido), self.assertRaises(ValueError):
                self.repositorio.consultar("s1", ultimos=invalido)

    def test_sessoes_da_mais_recente_para_a_mais_antiga(self):
        self.assertEqual(self.repositorio.sessoes(), [])
        self.repositorio.registrar(telemetria("antiga", 1))
        self.repositorio.registrar(telemetria("nova", 1))
        self.assertEqual(self.repositorio.sessoes(), ["nova", "antiga"])
        self.repositorio.registrar(telemetria("antiga", 2))
        self.assertEqual(self.repositorio.sessoes(), ["antiga", "nova"])

    def test_historico_persiste_apos_reabrir(self):
        self.repositorio.registrar(telemetria("s1", 1))
        self.repositorio.registrar(telemetria("s1", 2))
        reaberto = RepositorioHistorico(self.caminho)  # tela reiniciada
        self.assertEqual([r.ciclo for r in reaberto.consultar("s1")], [1, 2])
        self.assertFalse(reaberto.registrar(telemetria("s1", 2)))
        self.assertEqual(reaberto.contar(), 2)

    def test_arquivo_que_nao_e_banco_gera_erro_historico(self):
        invalido = Path(self._pasta.name) / "corrompido.sqlite3"
        invalido.write_bytes(b"isto nao e um banco SQLite" * 100)
        with self.assertRaises(ErroHistorico):
            RepositorioHistorico(invalido)
        self.assertEqual(invalido.read_bytes(), b"isto nao e um banco SQLite" * 100)

    def test_pasta_impossivel_gera_erro_historico(self):
        arquivo = Path(self._pasta.name) / "arquivo"
        arquivo.write_text("x")
        with self.assertRaises(ErroHistorico):
            RepositorioHistorico(arquivo / "historico.sqlite3")

    def test_chave_primaria_no_banco(self):
        # A deduplicação depende da chave do banco, não de uma checagem em memória.
        with closing(sqlite3.connect(self.caminho)) as conexao:
            colunas = conexao.execute("PRAGMA table_info(aquisicoes)").fetchall()
        chave = sorted((linha[5], linha[1]) for linha in colunas if linha[5] > 0)
        self.assertEqual(chave, [(1, "sessao"), (2, "ciclo")])


class TestExportarCsv(unittest.TestCase):
    def test_csv_tem_cabecalho_e_os_registros_consultados(self):
        with tempfile.TemporaryDirectory() as pasta:
            repositorio = RepositorioHistorico(Path(pasta) / "h.sqlite3")
            for ciclo in range(1, 5):
                repositorio.registrar(telemetria("s1", ciclo, nivel=50.0 + ciclo))
            repositorio.registrar(telemetria("s2", 1))
            consulta = repositorio.consultar("s1", ultimos=2)
        linhas = list(csv.reader(io.StringIO(exportar_csv(consulta))))
        self.assertEqual(tuple(linhas[0]), COLUNAS)
        self.assertEqual([(l[0], l[1], l[3]) for l in linhas[1:]], [("s1", "3", "53.0"), ("s1", "4", "54.0")])

    def test_campos_nulos_viram_vazio_e_sem_registros_so_cabecalho(self):
        registro = RegistroHistorico.de_telemetria(telemetria(comando_solicitado=None))
        linhas = list(csv.reader(io.StringIO(exportar_csv([registro]))))
        coluna = dict(zip(linhas[0], linhas[1]))
        self.assertEqual((coluna["comando_id"], coluna["comando_situacao"], coluna["alarmes"]), ("", "", ""))
        self.assertEqual(exportar_csv([]), ",".join(COLUNAS) + "\n")

    def test_sessao_com_virgula_e_aspas_e_escapada(self):
        registro = RegistroHistorico.de_telemetria(telemetria(sessao='a,"b"'))
        linhas = list(csv.reader(io.StringIO(exportar_csv([registro]))))
        self.assertEqual(linhas[1][0], 'a,"b"')


def registro(sessao, ciclo, ultimo_comando, comando_id):
    comando = None if comando_id is None else {
        "id": comando_id, "ciclo_emissao": ciclo, "atuadores": {"bomba": 0, "aquecedor": 0}, "situacao": "pendente"}
    return RegistroHistorico.de_telemetria(
        telemetria(sessao, ciclo, ultimo_comando=ultimo_comando, comando_solicitado=comando))


class TestConfirmacoes(unittest.TestCase):
    def test_modo_continuo_confirma_no_ciclo_seguinte(self):
        # Ciclo n emite o comando n; a planta mostra ultimo_comando = n - 1.
        registros = [registro("s1", c, c - 1, c) for c in (1, 2, 3)]
        self.assertEqual(confirmacoes(registros), ["sim", "sim", "aguardando"])

    def test_fronteira_ultimo_comando_igual_ao_id_confirma(self):
        registros = [registro("s1", 1, 0, 5), registro("s1", 2, 5, None)]
        self.assertEqual(confirmacoes(registros), ["sim", ""])

    def test_comando_nao_aceito_e_ciclo_sem_comando(self):
        # O id 5 nunca chegou à planta (ultimo_comando continua 4 nos ciclos seguintes).
        registros = [registro("s1", 1, 4, 5), registro("s1", 2, 4, None), registro("s1", 3, 4, None)]
        self.assertEqual(confirmacoes(registros), ["nao", "", ""])

    def test_sessoes_nao_se_misturam(self):
        # Na sessão nova os ids recomeçam: o ultimo_comando 9 de s1 não confirma nada em s2.
        registros = [registro("s2", 1, 0, 1), registro("s1", 8, 9, 10)]
        self.assertEqual(confirmacoes(registros), ["aguardando", "aguardando"])
        self.assertEqual(confirmacoes([]), [])


if __name__ == "__main__":
    unittest.main()
