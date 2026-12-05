/** Construit le JSON de requete a partir des formulaires. */
function num(form, name, bad) {
  const input = form.elements[name];
  const value = Number(input.value);
  const invalid = input.value.trim() === "" || !Number.isFinite(value);
  input.classList.toggle("invalid", invalid);
  if (invalid) bad.push(name);
  return value;
}

export function readSemelle(form) {
  const bad = [];
  const n = (name) => num(form, name, bad);
  const payload = {
    schema: 1,
    element: "semelle_isolee",
    poteau: { a_m: n("a_m"), b_m: n("b_m") },
    charges: { G_kN: n("G_kN"), Q_kN: n("Q_kN") },
    sol: { sigma_sol_kPa: n("sigma_sol_kPa") },
    materiaux: {
      fc28_MPa: n("fc28_MPa"), fe_MPa: n("fe_MPa"), enrobage_m: n("enrobage_m"),
      fissuration: form.elements.fissuration.value,
    },
  };
  return { payload, bad };
}

export function readPoutre(form) {
  const bad = [];
  const n = (name) => num(form, name, bad);
  const type = form.elements.chargement_type.value;
  const chargement = { type };
  if (type === "uniforme_appuis_simples") {
    Object.assign(chargement, {
      L_m: n("L_m"), g_kN_m: n("g_kN_m"), q_kN_m: n("q_kN_m"),
      inclure_poids_propre: form.elements.inclure_poids_propre.checked,
    });
    if (form.elements.gj_kN_m.value.trim() !== "") chargement.gj_kN_m = n("gj_kN_m");
  } else {
    Object.assign(chargement, { Mu_kNm: n("Mu_kNm"), Mser_kNm: n("Mser_kNm"), Vu_kN: n("Vu_kN") });
  }
  const payload = {
    schema: 1,
    element: "poutre",
    section: { b_m: n("b_m"), h_m: n("h_m"), enrobage_m: n("enrobage_m") },
    chargement,
    materiaux: { fc28_MPa: n("fc28_MPa"), fe_MPa: n("fe_MPa"), fissuration: form.elements.fissuration.value },
  };
  return { payload, bad };
}
