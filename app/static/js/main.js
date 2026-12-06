import { readSemelle, readPoutre } from "./form.js";
import { calculer } from "./api.js";
import { render } from "./render.js";

const forms = {
  poutre: { el: document.getElementById("form-poutre"), read: readPoutre },
  semelle_isolee: { el: document.getElementById("form-semelle"), read: readSemelle },
};
const selector = document.getElementById("element");
let last = null;

function showForm() {
  for (const [name, f] of Object.entries(forms)) f.el.hidden = name !== selector.value;
  document.getElementById("output").hidden = true;
}
selector.addEventListener("change", showForm);

/* Poutre : afficher uniquement les champs du mode de chargement choisi */
const modeSelect = forms.poutre.el.elements.chargement_type;
function showMode() {
  for (const block of forms.poutre.el.querySelectorAll("[data-mode]"))
    block.hidden = block.dataset.mode !== modeSelect.value;
}
modeSelect.addEventListener("change", showMode);
showMode();

for (const f of Object.values(forms)) {
  f.el.addEventListener("submit", async (ev) => {
    ev.preventDefault();
    const button = f.el.querySelector("button[type=submit]");
    const { payload, bad } = f.read(f.el);
    if (bad.length) {
      render({ statut: "erreur", message: "Veuillez renseigner des nombres valides.", champ: bad.join(", ") }, payload);
      return;
    }
    button.disabled = true;
    const res = await calculer(payload);
    button.disabled = false;
    last = { payload, res };
    render(res, payload);
  });
}

const exportBtn = document.getElementById("export");
exportBtn.addEventListener("click", async () => {
  if (!last) return;

  exportBtn.disabled = true;
  try {
    const response = await fetch("/api/export-pdf", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ entree: last.payload, sortie: last.res }),
    });

    if (!response.ok) {
      const erreurServeur = await response.text();
      console.error("Détail serveur :", response.status, erreurServeur);
      throw new Error(`Erreur serveur (${response.status})`);
    }


    const blob = await response.blob();
    const name = last.payload.element === "poutre" ? "poutre.pdf" : "semelle.pdf";
    const url = URL.createObjectURL(blob);

    const a = Object.assign(document.createElement("a"), {
      href: url,
      download: name,
    });
    a.click();
    URL.revokeObjectURL(url);
  } catch (err) {
    console.error(err);
    alert("Impossible de générer le PDF.");
  } finally {
    exportBtn.disabled = false;
  }
});
