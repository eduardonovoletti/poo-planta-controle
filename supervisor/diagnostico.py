"""Diagnósticos de aquisição calculados pelo supervisório (CENARIO, seção 6.1).

Com planta.json ausente ou inválido o controlador não grava telemetria, então esses
diagnósticos não podem vir na lista de alarmes: o supervisório os deduz do que lê.
"""

from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime
import math
from typing import Optional

from supervisor.telemetria import ErroTelemetria, Telemetria

LIMITE_OBSOLESCENCIA_S = 3.0


@dataclass(frozen=True)
class Diagnostico:
    codigo: str
    mensagem: str
    severidade: str


class MonitorAquisicao:
    """Decide se a telemetria lida ainda representa a planta."""

    def __init__(self, limite_obsolescencia_s: float = LIMITE_OBSOLESCENCIA_S):
        if type(limite_obsolescencia_s) not in (int, float) or not math.isfinite(limite_obsolescencia_s) \
                or limite_obsolescencia_s <= 0:
            raise ValueError("limite de obsolescencia deve ser numero finito positivo")
        self._limite = float(limite_obsolescencia_s)

    @property
    def limite(self) -> float:
        return self._limite

    def obsoleta(self, telemetria: Telemetria, agora: datetime) -> bool:
        # Estrito: com 3 s exatos ainda se toleram até 2 ciclos perdidos.
        return telemetria.idade(agora) > self._limite

    def avaliar(self, telemetria: Telemetria, agora: datetime) -> Optional[Diagnostico]:
        if not self.obsoleta(telemetria, agora):
            return None
        return Diagnostico(
            "AQUISICAO_OBSOLETA",
            f"Ultima aquisicao com {telemetria.idade(agora):.1f} s (limite {self._limite:g} s): "
            "os valores nao representam mais a planta.",
            "aviso",
        )

    @staticmethod
    def indisponivel(erro: ErroTelemetria) -> Diagnostico:
        return Diagnostico("AQUISICAO_INDISPONIVEL", f"Telemetria indisponivel: {erro}", "critico")
