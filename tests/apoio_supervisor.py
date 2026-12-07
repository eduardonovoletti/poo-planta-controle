"""Apoio dos testes autorais do supervisório: telemetria com valores escolhidos.

Não é descoberto como teste (o nome não começa com autorais_).
"""

import copy
from datetime import datetime, timedelta, timezone
import os
from pathlib import Path
from unittest.mock import patch

from planta.simulador import gravar_json

APP = Path(__file__).resolve().parents[1] / "supervisor" / "app.py"
INSTANTE = "2026-12-07T12:00:00Z"
AGORA = datetime(2026, 12, 7, 12, 0, 0, tzinfo=timezone.utc)

_BASE = {
    "versao": 1, "sessao": "sessao-teste", "ciclo": 3, "timestamp": INSTANTE,
    "leituras": [
        {"tag": "LT-01", "tipo": "nivel", "valor": 48.5, "unidade": "%", "status": "operando"},
        {"tag": "TT-01", "tipo": "temperatura", "valor": 26.2, "unidade": "C", "status": "operando"},
    ],
    "atuadores": {"bomba": 75.0, "aquecedor": 20.0},
    "ultimo_comando": 2, "erro_comando": None, "motivo_seguro": None, "alarmes": [],
    "comando_solicitado": {"id": 3, "ciclo_emissao": 3,
                           "atuadores": {"bomba": 100.0, "aquecedor": 0.0}, "situacao": "pendente"},
}


def documento(**alteracoes):
    """Telemetria válida (cópia nova); argumentos substituem campos da raiz."""
    doc = copy.deepcopy(_BASE)
    doc.update(copy.deepcopy(alteracoes))
    return doc


def instante_relativo(segundos):
    """Timestamp do contrato deslocado do relógio atual."""
    return (datetime.now(timezone.utc) + timedelta(seconds=segundos)).strftime("%Y-%m-%dT%H:%M:%SZ")


def documento_recente(**alteracoes):
    # Timestamp 60 s no futuro conta como idade zero (relógio da planta adiantado).
    # Assim a lentidão do AppTest não torna o dado obsoleto durante o teste.
    return documento(timestamp=instante_relativo(60), **alteracoes)


def gravar_telemetria(diretorio, doc):
    gravar_json(Path(diretorio) / "telemetria.json", doc)


def abrir_tela(diretorio):
    """Tela nova (estado dos widgets vazio), executada sobre a pasta do teste."""
    from streamlit.testing.v1 import AppTest

    return executar(AppTest.from_file(str(APP)), diretorio)


def executar(tela, diretorio):
    """Executa de novo a mesma tela, como uma atualização, sobre a pasta do teste.

    Cada execução completa relê POO_DADOS; fora deste patch a tela leria a pasta
    padrão `dados` do diretório corrente.
    """
    with patch.dict(os.environ, {"POO_DADOS": str(diretorio)}):
        return tela.run(timeout=30)


def textos(elementos):
    return [elemento.value for elemento in elementos]
