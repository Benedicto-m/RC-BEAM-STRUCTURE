import { readForm } from "./form.js";
import { calculer } from "./api.js";
import { render } from "./render.js";

const form = document.getElementById("form");
const button = form.querySelector("button");
let last = null;

form.addEventListener("submit", async (ev) => {
  ev.preventDefault();
  const { payload, bad } = readForm(form);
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

document.getElementById("export").addEventListener("click", () => {
  if (!last) return;
  const blob = new Blob([JSON.stringify({ entree: last.payload, sortie: last.res }, null, 2)],
                        { type: "application/json" });
  const a = Object.assign(document.createElement("a"), { href: URL.createObjectURL(blob), download: "semelle.json" });
  a.click();
  URL.revokeObjectURL(a.href);
});
