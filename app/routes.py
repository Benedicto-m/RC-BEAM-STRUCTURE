from flask import Blueprint, jsonify, render_template, request

from .engine_bridge import EngineError, run_engine

bp = Blueprint("main", __name__)


@bp.get("/")
def index():
    return render_template("index.html")


@bp.post("/api/calcul")
def calcul():
    payload = request.get_json(silent=True)
    if not isinstance(payload, dict):
        return jsonify(schema=1, statut="erreur", code="JSON_INVALIDE", champ="",
                       message="Le corps de la requete doit etre un objet JSON."), 400
    try:
        result, rc = run_engine(payload)
    except EngineError as exc:
        return jsonify(schema=1, statut="erreur", code="MOTEUR_INDISPONIBLE", champ="",
                       message=str(exc)), 500
    status = 200 if rc == 0 else (400 if rc == 1 else 500)
    return jsonify(result), status
