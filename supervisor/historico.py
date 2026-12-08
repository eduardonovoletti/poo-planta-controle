"""Histórico das aquisições em SQLite (padrão Repository).

A chave primária (sessao, ciclo) é a identidade da aquisição no contrato. Registrar
de novo a mesma aquisição, como acontece a cada atualização da tela, não cria linha.
O supervisório é o único escritor deste arquivo.
"""

from __future__ import annotations

from contextlib import closing
import csv
from dataclasses import astuple, dataclass, fields
import io
from pathlib import Path
import sqlite3
from typing import Iterable, Optional

from supervisor.telemetria import FORMATO_TIMESTAMP, Telemetria

ARQUIVO_HISTORICO = "historico.sqlite3"

_ESQUEMA = """
CREATE TABLE IF NOT EXISTS aquisicoes (
    sessao TEXT NOT NULL,
    ciclo INTEGER NOT NULL CHECK (ciclo >= 1),
    timestamp TEXT NOT NULL,
    nivel REAL NOT NULL,
    temperatura REAL NOT NULL,
    bomba REAL NOT NULL,
    aquecedor REAL NOT NULL,
    ultimo_comando INTEGER NOT NULL,
    comando_id INTEGER,
    comando_situacao TEXT,
    alarmes TEXT NOT NULL,
    PRIMARY KEY (sessao, ciclo)
)
"""


class ErroHistorico(RuntimeError):
    """Banco de histórico inacessível ou corrompido."""


@dataclass(frozen=True)
class RegistroHistorico:
    sessao: str
    ciclo: int
    timestamp: str
    nivel: float
    temperatura: float
    bomba: float
    aquecedor: float
    ultimo_comando: int
    comando_id: Optional[int]
    comando_situacao: Optional[str]
    alarmes: str  # códigos separados por ";" (vazio se nenhum)

    @classmethod
    def de_telemetria(cls, telemetria: Telemetria) -> "RegistroHistorico":
        comando = telemetria.comando_solicitado
        return cls(
            sessao=telemetria.sessao,
            ciclo=telemetria.ciclo,
            timestamp=telemetria.timestamp.strftime(FORMATO_TIMESTAMP),
            nivel=telemetria.leitura("nivel").valor,
            temperatura=telemetria.leitura("temperatura").valor,
            bomba=telemetria.atuadores.bomba,
            aquecedor=telemetria.atuadores.aquecedor,
            ultimo_comando=telemetria.ultimo_comando,
            comando_id=None if comando is None else comando.id,
            comando_situacao=None if comando is None else comando.situacao,
            alarmes=";".join(alarme.codigo for alarme in telemetria.alarmes),
        )


COLUNAS = tuple(campo.name for campo in fields(RegistroHistorico))


class RepositorioHistorico:
    """Guarda e consulta aquisições; a tela não conhece SQL."""

    def __init__(self, caminho):
        self._caminho = Path(caminho)
        try:
            self._caminho.parent.mkdir(parents=True, exist_ok=True)
        except OSError as erro:
            raise ErroHistorico(f"pasta do historico inacessivel: {erro}") from None
        self._executar(lambda con: con.execute(_ESQUEMA))

    def _executar(self, operacao):
        """Abre, executa numa transação e fecha: nada fica aberto entre atualizações da tela."""
        try:
            with closing(sqlite3.connect(self._caminho, timeout=5)) as conexao:
                with conexao:
                    return operacao(conexao)
        except sqlite3.Error as erro:
            raise ErroHistorico(f"historico {self._caminho.name}: {erro}") from None

    def registrar(self, telemetria: Telemetria) -> bool:
        """Devolve True se a aquisição era nova; a mesma sessão/ciclo é ignorada."""
        registro = RegistroHistorico.de_telemetria(telemetria)
        marcadores = ", ".join("?" for _ in COLUNAS)
        sql = f"INSERT OR IGNORE INTO aquisicoes ({', '.join(COLUNAS)}) VALUES ({marcadores})"
        return self._executar(lambda con: con.execute(sql, astuple(registro)).rowcount == 1)

    def consultar(self, sessao: Optional[str] = None, ultimos: Optional[int] = None) -> list:
        """Aquisições em ordem de ciclo (de uma sessão) ou de registro (todas).

        `ultimos` limita às N mais recentes, ainda devolvidas em ordem crescente.
        """
        if ultimos is not None and (type(ultimos) is not int or ultimos < 1):
            raise ValueError("ultimos deve ser inteiro positivo")
        ordem = "ciclo" if sessao is not None else "rowid"
        sql = f"SELECT {', '.join(COLUNAS)} FROM aquisicoes"
        parametros = []
        if sessao is not None:
            sql += " WHERE sessao = ?"
            parametros.append(sessao)
        sql += f" ORDER BY {ordem} DESC"
        if ultimos is not None:
            sql += " LIMIT ?"
            parametros.append(ultimos)
        linhas = self._executar(lambda con: con.execute(sql, parametros).fetchall())
        return [RegistroHistorico(*linha) for linha in reversed(linhas)]

    def sessoes(self) -> list:
        """Sessões registradas, da que recebeu aquisição mais recentemente para a mais antiga."""
        sql = "SELECT sessao FROM aquisicoes GROUP BY sessao ORDER BY MAX(rowid) DESC"
        return [linha[0] for linha in self._executar(lambda con: con.execute(sql).fetchall())]

    def contar(self, sessao: Optional[str] = None) -> int:
        if sessao is None:
            return self._executar(lambda con: con.execute("SELECT COUNT(*) FROM aquisicoes").fetchone()[0])
        return self._executar(
            lambda con: con.execute("SELECT COUNT(*) FROM aquisicoes WHERE sessao = ?", (sessao,)).fetchone()[0])


def confirmacoes(registros: Iterable[RegistroHistorico]) -> list:
    """Diz, para cada registro, se a planta aceitou o comando emitido naquele ciclo.

    O `comando_situacao` gravado é sempre o do instante da emissão (quase sempre
    "pendente"), porque a planta só confirma no ciclo seguinte. A confirmação aparece
    nos registros posteriores da mesma sessão, quando `ultimo_comando >= comando_id`.
    Devolve, na ordem recebida: "sim", "nao", "aguardando" (ainda não há registro
    posterior da sessão) ou "" (ciclo sem comando).
    """
    registros = list(registros)
    maior_aceito_depois = {}  # sessão -> maior ultimo_comando visto nos registros posteriores
    resultado = []
    for registro in reversed(registros):
        maior = maior_aceito_depois.get(registro.sessao)
        if registro.comando_id is None:
            resultado.append("")
        elif maior is None:
            resultado.append("aguardando")
        else:
            resultado.append("sim" if maior >= registro.comando_id else "nao")
        maior_aceito_depois[registro.sessao] = registro.ultimo_comando if maior is None \
            else max(maior, registro.ultimo_comando)
    resultado.reverse()
    return resultado


def exportar_csv(registros: Iterable[RegistroHistorico]) -> str:
    """CSV com cabeçalho e exatamente os registros recebidos (os da consulta da tela)."""
    saida = io.StringIO()
    escritor = csv.writer(saida, lineterminator="\n")
    escritor.writerow(COLUNAS)
    for registro in registros:
        escritor.writerow("" if valor is None else valor for valor in astuple(registro))
    return saida.getvalue()
