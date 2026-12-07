"""Leitura e validação de telemetria.json, o único arquivo que o supervisório lê.

O supervisório não confia no arquivo: confere forma, tipos, unidades e faixas antes
de mostrar qualquer valor. Um documento recusado vira ErroTelemetria e nunca vira
leitura nova na tela nem no histórico.
"""

from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime, timezone
import json
import math
from pathlib import Path
from typing import Optional

FORMATO_TIMESTAMP = "%Y-%m-%dT%H:%M:%SZ"
UNIDADES = {"nivel": "%", "temperatura": "C"}
SITUACOES_COMANDO = ("pendente", "confirmado", "expirado")
MOTIVOS_SEGUROS = (None, "sem_arquivo", "comando_invalido", "comando_expirado", "sem_comando")
CAMPOS_OBRIGATORIOS = frozenset({
    "versao", "sessao", "ciclo", "timestamp", "leituras", "atuadores",
    "ultimo_comando", "erro_comando", "motivo_seguro", "alarmes",
})
# Extensão do contrato publicada pelo controlador (ARQUITETURA, seção 6.1).
# É opcional porque o teste fornecido monta telemetria sem ela.
CAMPOS_OPCIONAIS = frozenset({"comando_solicitado"})


class ErroTelemetria(ValueError):
    """telemetria.json ausente, ilegível ou fora do contrato."""


@dataclass(frozen=True)
class Leitura:
    tag: str
    tipo: str
    valor: float
    unidade: str
    status: str


@dataclass(frozen=True)
class Atuadores:
    bomba: float
    aquecedor: float


@dataclass(frozen=True)
class Alarme:
    codigo: str
    mensagem: str
    severidade: str


@dataclass(frozen=True)
class ComandoSolicitado:
    id: int
    ciclo_emissao: int
    atuadores: Atuadores
    situacao: str


@dataclass(frozen=True)
class Confirmacao:
    """Como a tela descreve o último comando: só compara ids, não recalcula a política."""

    estado: str  # sem_comando | confirmado | aguardando | expirado
    texto: str


@dataclass(frozen=True)
class Telemetria:
    sessao: str
    ciclo: int
    timestamp: datetime
    leituras: tuple
    atuadores: Atuadores
    ultimo_comando: int
    erro_comando: Optional[str]
    motivo_seguro: Optional[str]
    alarmes: tuple
    comando_solicitado: Optional[ComandoSolicitado]

    def leitura(self, tipo: str) -> Leitura:
        for leitura in self.leituras:
            if leitura.tipo == tipo:
                return leitura
        raise KeyError(tipo)

    def idade(self, agora: datetime) -> float:
        """Segundos desde a aquisição; relógio adiantado da planta conta como zero."""
        return max(0.0, (agora - self.timestamp).total_seconds())

    def confirmacao(self) -> Confirmacao:
        comando = self.comando_solicitado
        if comando is None:
            return Confirmacao("sem_comando", "Nenhum comando do controlador nesta telemetria.")
        if comando.situacao == "expirado":
            return Confirmacao("expirado", f"Comando #{comando.id} expirou sem um comando novo aceito; "
                                           "a planta zera os atuadores.")
        if self.ultimo_comando >= comando.id:
            return Confirmacao("confirmado", f"Planta confirmou o comando #{comando.id}.")
        return Confirmacao("aguardando", f"Comando #{comando.id} aguardando a planta "
                                         f"(último aceito: #{self.ultimo_comando}).")


def _recusar_constante(nome):
    raise ErroTelemetria(f"numero nao finito no JSON: {nome}")


def _texto(valor, campo, *, vazio=False) -> str:
    if not isinstance(valor, str) or (not vazio and not valor):
        raise ErroTelemetria(f"{campo} deve ser texto nao vazio")
    return valor


def _texto_ou_nulo(valor, campo) -> Optional[str]:
    return None if valor is None else _texto(valor, campo, vazio=True)


def _inteiro(valor, campo, minimo) -> int:
    # bool é subclasse de int em Python; o contrato recusa true/false como número.
    if type(valor) is not int or valor < minimo:
        raise ErroTelemetria(f"{campo} deve ser inteiro >= {minimo}")
    return valor


def _percentual(valor, campo) -> float:
    if type(valor) not in (int, float) or not math.isfinite(valor) or not 0 <= valor <= 100:
        raise ErroTelemetria(f"{campo} deve ser numero finito entre 0 e 100")
    return float(valor)


def _objeto(valor, campo, chaves) -> dict:
    if not isinstance(valor, dict):
        raise ErroTelemetria(f"{campo} deve ser objeto JSON")
    if set(valor) != set(chaves):
        raise ErroTelemetria(f"{campo} deve ter exatamente os campos {sorted(chaves)}")
    return valor


class LeitorTelemetria:
    """Converte telemetria.json em Telemetria, recusando qualquer desvio do contrato."""

    @staticmethod
    def ler(caminho) -> Telemetria:
        caminho = Path(caminho)
        try:
            texto = caminho.read_text(encoding="utf-8")
        except FileNotFoundError:
            raise ErroTelemetria(f"{caminho.name} ausente") from None
        except (OSError, UnicodeDecodeError) as erro:
            raise ErroTelemetria(f"{caminho.name} ilegivel: {erro}") from None
        try:
            documento = json.loads(texto, parse_constant=_recusar_constante)
        except json.JSONDecodeError as erro:
            raise ErroTelemetria(f"{caminho.name} com JSON invalido: {erro}") from None
        return LeitorTelemetria.converter(documento)

    @staticmethod
    def converter(documento) -> Telemetria:
        if not isinstance(documento, dict):
            raise ErroTelemetria("telemetria deve ser objeto JSON")
        faltando = CAMPOS_OBRIGATORIOS - set(documento)
        if faltando:
            raise ErroTelemetria(f"campos ausentes: {sorted(faltando)}")
        extras = set(documento) - CAMPOS_OBRIGATORIOS - CAMPOS_OPCIONAIS
        if extras:
            raise ErroTelemetria(f"campos desconhecidos: {sorted(extras)}")
        if type(documento["versao"]) is not int or documento["versao"] != 1:
            raise ErroTelemetria("versao deve ser o inteiro 1")
        motivo = _texto_ou_nulo(documento["motivo_seguro"], "motivo_seguro")
        if motivo not in MOTIVOS_SEGUROS:
            raise ErroTelemetria(f"motivo_seguro desconhecido: {motivo}")
        return Telemetria(
            sessao=_texto(documento["sessao"], "sessao"),
            ciclo=_inteiro(documento["ciclo"], "ciclo", 1),
            timestamp=LeitorTelemetria.converter_timestamp(documento["timestamp"]),
            leituras=LeitorTelemetria._leituras(documento["leituras"]),
            atuadores=LeitorTelemetria._atuadores(documento["atuadores"], "atuadores"),
            ultimo_comando=_inteiro(documento["ultimo_comando"], "ultimo_comando", 0),
            erro_comando=_texto_ou_nulo(documento["erro_comando"], "erro_comando"),
            motivo_seguro=motivo,
            alarmes=LeitorTelemetria._alarmes(documento["alarmes"]),
            comando_solicitado=LeitorTelemetria._comando(documento.get("comando_solicitado")),
        )

    @staticmethod
    def converter_timestamp(texto) -> datetime:
        _texto(texto, "timestamp")
        try:
            instante = datetime.strptime(texto, FORMATO_TIMESTAMP)
        except ValueError:
            raise ErroTelemetria(f"timestamp fora do formato AAAA-MM-DDTHH:MM:SSZ: {texto}") from None
        # strptime aceita "2026-1-5"; a volta pelo formato exige os zeros do contrato.
        if instante.strftime(FORMATO_TIMESTAMP) != texto:
            raise ErroTelemetria(f"timestamp fora do formato AAAA-MM-DDTHH:MM:SSZ: {texto}")
        return instante.replace(tzinfo=timezone.utc)

    @staticmethod
    def _leituras(lista) -> tuple:
        if not isinstance(lista, list):
            raise ErroTelemetria("leituras deve ser lista")
        leituras = []
        for indice, item in enumerate(lista):
            campo = f"leituras[{indice}]"
            item = _objeto(item, campo, ("tag", "tipo", "valor", "unidade", "status"))
            tipo = _texto(item["tipo"], f"{campo}.tipo")
            if tipo not in UNIDADES:
                raise ErroTelemetria(f"{campo}.tipo desconhecido: {tipo}")
            if item["unidade"] != UNIDADES[tipo]:
                raise ErroTelemetria(f"{campo}: {tipo} deve usar unidade {UNIDADES[tipo]}")
            if item["status"] != "operando":
                raise ErroTelemetria(f"{campo}.status deve ser operando")
            leituras.append(Leitura(
                tag=_texto(item["tag"], f"{campo}.tag"), tipo=tipo,
                valor=_percentual(item["valor"], f"{campo}.valor"),
                unidade=item["unidade"], status=item["status"],
            ))
        tipos = sorted(leitura.tipo for leitura in leituras)
        if tipos != sorted(UNIDADES):
            raise ErroTelemetria("leituras deve ter exatamente um nivel e uma temperatura")
        return tuple(leituras)

    @staticmethod
    def _atuadores(valor, campo) -> Atuadores:
        valor = _objeto(valor, campo, ("bomba", "aquecedor"))
        return Atuadores(bomba=_percentual(valor["bomba"], f"{campo}.bomba"),
                         aquecedor=_percentual(valor["aquecedor"], f"{campo}.aquecedor"))

    @staticmethod
    def _alarmes(lista) -> tuple:
        if not isinstance(lista, list):
            raise ErroTelemetria("alarmes deve ser lista")
        alarmes = []
        for indice, item in enumerate(lista):
            campo = f"alarmes[{indice}]"
            item = _objeto(item, campo, ("codigo", "mensagem", "severidade"))
            alarmes.append(Alarme(codigo=_texto(item["codigo"], f"{campo}.codigo"),
                                  mensagem=_texto(item["mensagem"], f"{campo}.mensagem"),
                                  severidade=_texto(item["severidade"], f"{campo}.severidade")))
        return tuple(alarmes)

    @staticmethod
    def _comando(valor) -> Optional[ComandoSolicitado]:
        if valor is None:
            return None
        valor = _objeto(valor, "comando_solicitado", ("id", "ciclo_emissao", "atuadores", "situacao"))
        situacao = valor["situacao"]
        if situacao not in SITUACOES_COMANDO:
            raise ErroTelemetria(f"comando_solicitado.situacao desconhecida: {situacao}")
        return ComandoSolicitado(
            id=_inteiro(valor["id"], "comando_solicitado.id", 1),
            ciclo_emissao=_inteiro(valor["ciclo_emissao"], "comando_solicitado.ciclo_emissao", 1),
            atuadores=LeitorTelemetria._atuadores(valor["atuadores"], "comando_solicitado.atuadores"),
            situacao=situacao,
        )
