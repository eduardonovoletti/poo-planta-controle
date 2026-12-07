"""MonitorAquisicao e Telemetria.idade: diagnósticos de aquisição indisponível e obsoleta."""

from datetime import timedelta
import unittest

from apoio_supervisor import AGORA, documento
from supervisor.diagnostico import LIMITE_OBSOLESCENCIA_S, MonitorAquisicao
from supervisor.telemetria import ErroTelemetria, LeitorTelemetria

TELEMETRIA = LeitorTelemetria.converter(documento())  # timestamp = AGORA


class TestMonitorAquisicao(unittest.TestCase):
    def setUp(self):
        self.monitor = MonitorAquisicao()

    def test_idade_conta_desde_o_timestamp(self):
        self.assertEqual(TELEMETRIA.idade(AGORA), 0.0)
        self.assertEqual(TELEMETRIA.idade(AGORA + timedelta(seconds=2.5)), 2.5)

    def test_timestamp_no_futuro_conta_como_idade_zero(self):
        self.assertEqual(TELEMETRIA.idade(AGORA - timedelta(seconds=10)), 0.0)
        self.assertIsNone(self.monitor.avaliar(TELEMETRIA, AGORA - timedelta(seconds=10)))

    def test_limite_de_obsolescencia_e_estrito(self):
        self.assertEqual(LIMITE_OBSOLESCENCIA_S, 3.0)
        self.assertFalse(self.monitor.obsoleta(TELEMETRIA, AGORA + timedelta(seconds=2.999)))
        self.assertFalse(self.monitor.obsoleta(TELEMETRIA, AGORA + timedelta(seconds=3)))
        self.assertTrue(self.monitor.obsoleta(TELEMETRIA, AGORA + timedelta(seconds=3.001)))

    def test_obsoleta_gera_diagnostico(self):
        self.assertIsNone(self.monitor.avaliar(TELEMETRIA, AGORA + timedelta(seconds=3)))
        diagnostico = self.monitor.avaliar(TELEMETRIA, AGORA + timedelta(seconds=10))
        self.assertEqual((diagnostico.codigo, diagnostico.severidade), ("AQUISICAO_OBSOLETA", "aviso"))
        self.assertIn("10.0 s", diagnostico.mensagem)

    def test_indisponivel_leva_o_motivo(self):
        diagnostico = MonitorAquisicao.indisponivel(ErroTelemetria("telemetria.json ausente"))
        self.assertEqual((diagnostico.codigo, diagnostico.severidade), ("AQUISICAO_INDISPONIVEL", "critico"))
        self.assertIn("telemetria.json ausente", diagnostico.mensagem)

    def test_limite_configuravel_e_validado(self):
        monitor = MonitorAquisicao(10)
        self.assertFalse(monitor.obsoleta(TELEMETRIA, AGORA + timedelta(seconds=10)))
        self.assertTrue(monitor.obsoleta(TELEMETRIA, AGORA + timedelta(seconds=10.5)))
        for limite in (0, -1, float("nan"), float("inf"), "3", True):
            with self.subTest(limite=limite), self.assertRaises(ValueError):
                MonitorAquisicao(limite)


if __name__ == "__main__":
    unittest.main()
