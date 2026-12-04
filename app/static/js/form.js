/** Construit le JSON de requete a partir du formulaire. */
const NUM_FIELDS = {
  poteau: ["a_m", "b_m"],
  charges: ["G_kN", "Q_kN"],
  sol: ["sigma_sol_kPa"],
  materiaux: ["fc28_MPa", "fe_MPa", "enrobage_m"],
};

export function readForm(form) {
  const payload = { schema: 1, element: "semelle_isolee" };
  const bad = [];
  for (const [group, names] of Object.entries(NUM_FIELDS)) {
    payload[group] = {};
    for (const name of names) {
      const input = form.elements[name];
      const value = Number(input.value);
      input.classList.toggle("invalid", input.value.trim() === "" || !Number.isFinite(value));
      if (input.classList.contains("invalid")) bad.push(name);
      payload[group][name] = value;
    }
  }
  payload.materiaux.fissuration = form.elements.fissuration.value;
  return { payload, bad };
}
