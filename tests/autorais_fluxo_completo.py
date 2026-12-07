"""Caminho completo: planta (semente fixa) -> controlador C++ -> telemetria -> tela."""

import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from apoio_supervisor import abrir_tela, textos
from planta.simulador import Planta, gravar_json
from supervisor.historico import ARQUIVO_HISTORICO, RepositorioHistorico

CONTROLADOR = os.environ.get("POO_CONTROLADOR")


@unittest.skipUnless(CONTROLADOR, "rode por make test, que informa o executavel do controlador")
class TestFluxoCompleto(unittest.TestCase):
    def controlar(self, dados):
        processo = subprocess.run([CONTROLADOR, "--dados", str(dados), "--uma-vez"],
                                  capture_output=True, text=True, timeout=10)
        self.assertEqual(processo.returncode, 0, processo.stderr)

    def test_planta_ate_a_tela(self):
        with tempfile.TemporaryDirectory() as diretorio:
            dados = Path(diretorio)
            planta = Planta(seed=7, sessao="fluxo-completo")

            # Ciclo 1: sem comando, a planta parte do estado seguro.
            gravar_json(dados / "planta.json", planta.passo(dados / "comando_planta.json"))
            self.controlar(dados)
            comando = json.loads((dados / "comando_planta.json").read_text(encoding="utf-8"))
            self.assertEqual((comando["sessao"], comando["id"]), ("fluxo-completo", 1))
            tela = abrir_tela(dados)
            self.assertIn("Comando #1 aguardando a planta (último aceito: #0).", textos(tela.info))

            # Ciclo 2: a planta aplica o comando 1 e o controlador já pede o 2.
            estado = planta.passo(dados / "comando_planta.json")
            self.assertEqual(estado["ultimo_comando"], 1)
            gravar_json(dados / "planta.json", estado)
            self.controlar(dados)
            tela = abrir_tela(dados)
            self.assertFalse(tela.exception)

            leituras = {linha["Tag"]: linha["Valor"] for linha in tela.dataframe[0].value.to_dict("records")}
            self.assertEqual(leituras, {"LT-01": estado["leituras"][0]["valor"],
                                        "TT-01": estado["leituras"][1]["valor"]})
            bomba, aquecedor = (m.value for m in tela.metric[4:6])
            self.assertEqual((bomba, aquecedor), (f"{estado['atuadores']['bomba']:.1f} %",
                                                  f"{estado['atuadores']['aquecedor']:.1f} %"))
            self.assertIn("Comando #2 aguardando a planta (último aceito: #1).", textos(tela.info))

            registros = RepositorioHistorico(dados / ARQUIVO_HISTORICO).consultar("fluxo-completo")
            self.assertEqual([(r.ciclo, r.ultimo_comando, r.comando_id) for r in registros], [(1, 0, 1), (2, 1, 2)])
            self.assertEqual(registros[1].nivel, estado["leituras"][0]["valor"])


if __name__ == "__main__":
    unittest.main()
