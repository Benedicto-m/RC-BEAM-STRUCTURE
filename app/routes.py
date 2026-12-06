import io
import unicodedata
from datetime import datetime
from flask import Blueprint, jsonify, render_template, request, send_file
from fpdf import FPDF

from .engine_bridge import EngineError, run_engine

bp = Blueprint("main", __name__)


def nettoyer_texte(texte):
    """Nettoie les accents et symboles incompatibles avec la police Helvetica."""
    s = str(texte)
    remplacements = {
        "²": "2", "³": "3", "Ø": "D", "ø": "d",
        "≥": ">=", "≤": "<=", "±": "+/-", "×": "x", "°": " deg"
    }
    for k, v in remplacements.items():
        s = s.replace(k, v)
    return unicodedata.normalize("NFKD", s).encode("latin-1", "ignore").decode("latin-1")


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


@bp.post("/api/export-pdf")
def export_pdf():
    data = request.get_json(silent=True)
    if not isinstance(data, dict):
        return jsonify(schema=1, statut="erreur", code="JSON_INVALIDE", champ="",
                       message="Donnees invalides pour l'export PDF."), 400

    entree = data.get("entree") or {}
    sortie = data.get("sortie") or {}

    is_poutre = entree.get("element") == "poutre"
    titre = "Note de calcul - Poutre" if is_poutre else "Note de calcul - Semelle"
    nom_fichier = "poutre.pdf" if is_poutre else "semelle.pdf"

    pdf = FPDF()
    pdf.add_page()
    pdf.set_auto_page_break(auto=True, margin=15)

    # En-tête
    pdf.set_font("Helvetica", "B", 16)
    pdf.set_text_color(44, 62, 80)
    pdf.cell(0, 10, titre, new_x="LMARGIN", new_y="NEXT")

    pdf.set_font("Helvetica", "I", 10)
    pdf.set_text_color(127, 140, 141)
    date_jour = datetime.now().strftime("%d/%m/%Y a %H:%M")
    pdf.cell(0, 8, f"Genere le {date_jour}", new_x="LMARGIN", new_y="NEXT")
    pdf.ln(5)

    def ajouter_ligne(cle, val):
        pdf.cell(95, 8, nettoyer_texte(cle)[:45], border=1)
        pdf.cell(95, 8, nettoyer_texte(val)[:45], border=1, new_x="LMARGIN", new_y="NEXT")

    def ajouter_section(titre_section, dictionnaire):
        pdf.set_font("Helvetica", "B", 12)
        pdf.set_text_color(41, 128, 185)
        pdf.cell(0, 10, nettoyer_texte(titre_section), new_x="LMARGIN", new_y="NEXT")

        pdf.set_font("Helvetica", "B", 10)
        pdf.set_fill_color(240, 244, 248)
        pdf.set_text_color(0, 0, 0)
        pdf.cell(95, 8, "Parametre", border=1, fill=True)
        pdf.cell(95, 8, "Valeur", border=1, fill=True, new_x="LMARGIN", new_y="NEXT")

        pdf.set_font("Helvetica", "", 10)
        for cle, val in dictionnaire.items():
            if cle in ("element", "schema", "statut"):
                continue
            if isinstance(val, dict):
                for sous_cle, sous_val in val.items():
                    ajouter_ligne(f"{cle} - {sous_cle}", sous_val)
            elif isinstance(val, list):
                ajouter_ligne(cle, ", ".join(str(x) for x in val))
            else:
                ajouter_ligne(cle, val)
        pdf.ln(6)

    ajouter_section("1. Donnees d'entree", entree)
    ajouter_section("2. Resultats du calcul", sortie)

    buffer = io.BytesIO(bytes(pdf.output()))
    buffer.seek(0)

    return send_file(
        buffer,
        as_attachment=True,
        download_name=nom_fichier,
        mimetype="application/pdf"
    )
