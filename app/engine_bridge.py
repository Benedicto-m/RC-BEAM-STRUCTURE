"""Appel du moteur C (executable CLI) : JSON sur stdin, JSON sur stdout."""
import json
import os
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE = os.environ.get("BAEL_EXE", str(ROOT / "engine" / "build" / "bael_cli"))
TIMEOUT_S = 5


class EngineError(RuntimeError):
    pass


def run_engine(payload: dict) -> tuple[dict, int]:
    """Retourne (reponse_json, code_retour_du_moteur)."""
    try:
        # Liste d'arguments, jamais de shell : aucune injection possible.
        proc = subprocess.run(
            [EXE],
            input=json.dumps(payload),
            capture_output=True,
            text=True,
            timeout=TIMEOUT_S,
            check=False,
        )
    except FileNotFoundError as exc:
        raise EngineError("Moteur introuvable : compilez-le avec 'make' dans engine/.") from exc
    except subprocess.TimeoutExpired as exc:
        raise EngineError("Le moteur a depasse le delai autorise.") from exc

    try:
        return json.loads(proc.stdout), proc.returncode
    except json.JSONDecodeError as exc:
        raise EngineError("Reponse du moteur illisible.") from exc
