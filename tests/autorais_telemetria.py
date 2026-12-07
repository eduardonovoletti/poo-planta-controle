"""LeitorTelemetria e Telemetria: validação da entrada do supervisório e confirmação do comando."""

import json
from pathlib import Path
import tempfile
import unittest

from apoio_supervisor import documento
from supervisor.telemetria import ErroTelemetria, LeitorTelemetria


def converter(doc):
    return LeitorTelemetria.converter(doc)


class TestLeitorTelemetria(unittest.TestCase):
    def test_telemetria_valida_preserva_os_dados(self):
        telemetria = converter(documento())
        self.assertEqual((telemetria.sessao, telemetria.ciclo), ("sessao-teste", 3))
        self.assertEqual(telemetria.timestamp.isoformat(), "2026-12-07T12:00:00+00:00")
        self.assertEqual(telemetria.leitura("nivel").valor, 48.5)
        self.assertEqual(telemetria.leitura("nivel").tag, "LT-01")
        self.assertEqual(telemetria.leitura("temperatura").unidade, "C")
        self.assertEqual((telemetria.atuadores.bomba, telemetria.atuadores.aquecedor), (75.0, 20.0))
        self.assertEqual(telemetria.ultimo_comando, 2)
        comando = telemetria.comando_solicitado
        self.assertEqual((comando.id, comando.ciclo_emissao, comando.situacao), (3, 3, "pendente"))
        self.assertEqual((comando.atuadores.bomba, comando.atuadores.aquecedor), (100.0, 0.0))

    def test_alarmes_sao_lidos_na_ordem(self):
        alarmes = [{"codigo": "NIVEL_BAIXO", "mensagem": "Nivel baixo", "severidade": "critico"},
                   {"codigo": "TEMP_ALTA", "mensagem": "Temperatura alta", "severidade": "aviso"}]
        telemetria = converter(documento(alarmes=alarmes))
        self.assertEqual([(a.codigo, a.severidade) for a in telemetria.alarmes],
                         [("NIVEL_BAIXO", "critico"), ("TEMP_ALTA", "aviso")])

    def test_sem_comando_solicitado_e_aceita(self):
        # O teste fornecido pelo professor monta a telemetria sem esse campo.
        doc = documento()
        del doc["comando_solicitado"]
        self.assertIsNone(converter(doc).comando_solicitado)
        self.assertIsNone(converter(documento(comando_solicitado=None)).comando_solicitado)

    def test_fronteiras_de_valores(self):
        leituras = [{"tag": "LT-01", "tipo": "nivel", "valor": 0, "unidade": "%", "status": "operando"},
                    {"tag": "TT-01", "tipo": "temperatura", "valor": 100.0, "unidade": "C", "status": "operando"}]
        telemetria = converter(documento(leituras=leituras, ciclo=1, ultimo_comando=0))
        self.assertEqual((telemetria.leitura("nivel").valor, telemetria.leitura("temperatura").valor), (0.0, 100.0))
        self.assertEqual(telemetria.ciclo, 1)
        for valor in (-0.001, 100.001):
            leituras[0]["valor"] = valor
            with self.subTest(valor=valor), self.assertRaises(ErroTelemetria):
                converter(documento(leituras=leituras))

    def test_tipos_errados_sao_recusados(self):
        casos = {
            "versao booleana": {"versao": True},
            "versao 2": {"versao": 2},
            "ciclo texto": {"ciclo": "3"},
            "ciclo real": {"ciclo": 3.0},
            "ciclo zero": {"ciclo": 0},
            "ultimo_comando negativo": {"ultimo_comando": -1},
            "ultimo_comando booleano": {"ultimo_comando": False},
            "sessao vazia": {"sessao": ""},
            "sessao nula": {"sessao": None},
            "bomba texto": {"atuadores": {"bomba": "75", "aquecedor": 20}},
            "bomba booleana": {"atuadores": {"bomba": True, "aquecedor": 20}},
            "atuador extra": {"atuadores": {"bomba": 1, "aquecedor": 2, "valvula": 3}},
            "atuadores como lista": {"atuadores": [75, 20]},
            "leituras como objeto": {"leituras": {}},
            "motivo desconhecido": {"motivo_seguro": "falta_de_energia"},
            "alarmes objeto": {"alarmes": {}},
            "alarme sem severidade": {"alarmes": [{"codigo": "X", "mensagem": "m"}]},
            "alarme com codigo vazio": {"alarmes": [{"codigo": "", "mensagem": "m", "severidade": "aviso"}]},
            "situacao desconhecida": {"comando_solicitado": {"id": 3, "ciclo_emissao": 3, "situacao": "recusado",
                                                             "atuadores": {"bomba": 1, "aquecedor": 1}}},
            "comando id zero": {"comando_solicitado": {"id": 0, "ciclo_emissao": 3, "situacao": "pendente",
                                                       "atuadores": {"bomba": 1, "aquecedor": 1}}},
            "comando acima de 100": {"comando_solicitado": {"id": 3, "ciclo_emissao": 3, "situacao": "pendente",
                                                            "atuadores": {"bomba": 101, "aquecedor": 1}}},
        }
        for nome, alteracao in casos.items():
            with self.subTest(nome), self.assertRaises(ErroTelemetria):
                converter(documento(**alteracao))

    def test_leituras_incoerentes_sao_recusadas(self):
        nivel = {"tag": "LT-01", "tipo": "nivel", "valor": 48.5, "unidade": "%", "status": "operando"}
        temperatura = {"tag": "TT-01", "tipo": "temperatura", "valor": 26.2, "unidade": "C", "status": "operando"}
        casos = {
            "nivel em C": [dict(nivel, unidade="C"), temperatura],
            "temperatura em %": [nivel, dict(temperatura, unidade="%")],
            "tipo pressao": [dict(nivel, tipo="pressao"), temperatura],
            "status falha com valor nulo": [dict(nivel, status="falha", valor=None), temperatura],
            "tag vazia": [dict(nivel, tag=""), temperatura],
            "sem temperatura": [nivel],
            "nivel duplicado": [nivel, nivel],
            "campo extra na leitura": [dict(nivel, origem="x"), temperatura],
            "leituras vazias": [],
            "leitura que nao e objeto": [48.5, temperatura],
        }
        for nome, leituras in casos.items():
            with self.subTest(nome), self.assertRaises(ErroTelemetria):
                converter(documento(leituras=leituras))

    def test_campos_faltando_ou_extras_sao_recusados(self):
        for campo in ("sessao", "ciclo", "timestamp", "leituras", "atuadores", "ultimo_comando",
                      "erro_comando", "motivo_seguro", "alarmes", "versao"):
            doc = documento()
            del doc[campo]
            with self.subTest(faltando=campo), self.assertRaises(ErroTelemetria):
                converter(doc)
        with self.assertRaises(ErroTelemetria):
            converter(documento(operador="x"))

    def test_timestamp_fora_do_formato_e_recusado(self):
        self.assertEqual(LeitorTelemetria.converter_timestamp("2024-02-29T23:59:59Z").day, 29)
        for texto in ("2026-12-07 12:00:00Z", "2026-12-07T12:00:00", "2026-12-7T12:00:00Z",
                      "2026-02-30T12:00:00Z", "2026-12-07T24:00:00Z", "", 1733572800):
            with self.subTest(texto=texto), self.assertRaises(ErroTelemetria):
                LeitorTelemetria.converter_timestamp(texto)

    def test_documentos_invalidos_e_arquivo_ausente(self):
        with tempfile.TemporaryDirectory() as diretorio:
            caminho = Path(diretorio) / "telemetria.json"
            with self.assertRaisesRegex(ErroTelemetria, "ausente"):
                LeitorTelemetria.ler(caminho)
            invalidos = ["{", "", "null", "[]", "{}", "\"texto\"",
                         json.dumps(documento()).replace("48.5", "NaN"),
                         json.dumps(documento()).replace("48.5", "Infinity")]
            for conteudo in invalidos:
                caminho.write_text(conteudo, encoding="utf-8")
                with self.subTest(conteudo=conteudo[:30]), self.assertRaises(ErroTelemetria):
                    LeitorTelemetria.ler(caminho)
            caminho.write_bytes(b"\xff\xfe{")
            with self.assertRaises(ErroTelemetria):
                LeitorTelemetria.ler(caminho)

    def test_ler_arquivo_valido(self):
        with tempfile.TemporaryDirectory() as diretorio:
            caminho = Path(diretorio) / "telemetria.json"
            caminho.write_text(json.dumps(documento()), encoding="utf-8")
            self.assertEqual(LeitorTelemetria.ler(caminho), converter(documento()))


class TestConfirmacao(unittest.TestCase):
    def comando(self, id_, situacao="pendente"):
        return {"id": id_, "ciclo_emissao": 3, "atuadores": {"bomba": 100, "aquecedor": 0}, "situacao": situacao}

    def test_planta_ainda_nao_aceitou(self):
        confirmacao = converter(documento(ultimo_comando=2, comando_solicitado=self.comando(3))).confirmacao()
        self.assertEqual(confirmacao.estado, "aguardando")
        self.assertIn("#3", confirmacao.texto)
        self.assertIn("#2", confirmacao.texto)

    def test_ultimo_comando_igual_ao_id_confirma(self):
        confirmacao = converter(documento(ultimo_comando=3, comando_solicitado=self.comando(3))).confirmacao()
        self.assertEqual(confirmacao.estado, "confirmado")
        self.assertIn("#3", confirmacao.texto)
        # Um id aceito maior que o pedido também mostra que o pedido passou pela planta.
        self.assertEqual(converter(documento(ultimo_comando=4, comando_solicitado=self.comando(3)))
                         .confirmacao().estado, "confirmado")

    def test_expirado_prevalece(self):
        doc = documento(ultimo_comando=3, motivo_seguro="comando_expirado",
                        comando_solicitado=self.comando(3, "expirado"))
        self.assertEqual(converter(doc).confirmacao().estado, "expirado")

    def test_sem_comando(self):
        self.assertEqual(converter(documento(comando_solicitado=None)).confirmacao().estado, "sem_comando")


if __name__ == "__main__":
    unittest.main()
