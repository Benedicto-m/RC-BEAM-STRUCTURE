const $ = (id) => document.getElementById(id);

function card(k, v) {
  const div = document.createElement("div");
  div.className = "card";
  div.innerHTML = `<div class="k"></div><div class="v"></div>`;
  div.firstChild.textContent = k;
  div.lastChild.textContent = v;
  return div;
}

function svgPlan(r, poteau) {
  const size = 300, pad = 20, ns = "http://www.w3.org/2000/svg";
  const k = (size - 2 * pad) / Math.max(r.A_m, r.B_m);
  const w = r.A_m * k, h = r.B_m * k, x0 = (size - w) / 2, y0 = (size - h) / 2;
  const svg = document.createElementNS(ns, "svg");
  svg.setAttribute("viewBox", `0 0 ${size} ${size}`);
  svg.setAttribute("role", "img");
  svg.setAttribute("aria-label", "Plan de la semelle avec ses armatures");
  const add = (tag, attrs) => {
    const el = document.createElementNS(ns, tag);
    for (const [a, v] of Object.entries(attrs)) el.setAttribute(a, v);
    svg.appendChild(el);
  };
  add("rect", { class: "semelle", x: x0, y: y0, width: w, height: h });
  const enr = 0.05 * k;
  const lines = (n, horizontal) => {
    const len = horizontal ? h : w;
    for (let i = 0; i < n; i++) {
      const t = enr + (i * (len - 2 * enr)) / Math.max(n - 1, 1);
      if (horizontal) add("line", { class: "bar", x1: x0 + enr, x2: x0 + w - enr, y1: y0 + t, y2: y0 + t });
      else add("line", { class: "bar", y1: y0 + enr, y2: y0 + h - enr, x1: x0 + t, x2: x0 + t });
    }
  };
  lines(r.armatures.n_A, true);   // barres // A (horizontales)
  lines(r.armatures.n_B, false);  // barres // B (verticales)
  const pw = poteau.a_m * k, ph = poteau.b_m * k;
  add("rect", { class: "poteau", x: (size - pw) / 2, y: (size - ph) / 2, width: pw, height: ph });
  return svg;
}

export function render(res, payload) {
  $("output").hidden = false;
  const msg = $("message"), summary = $("summary"), drawing = $("drawing"), body = $("steps").tBodies[0];
  summary.replaceChildren(); drawing.replaceChildren(); body.replaceChildren();
  msg.className = ""; msg.replaceChildren();

  if (res.statut !== "ok") {
    msg.className = "error";
    msg.textContent = `${res.message}${res.champ ? " (champ : " + res.champ + ")" : ""}`;
    $("export").hidden = true;
    return;
  }
  $("export").hidden = false;
  const r = res.resultat;
  const cards = document.createElement("div");
  cards.className = "cards";
  cards.append(
    card("Semelle A × B", `${r.A_m.toFixed(2)} × ${r.B_m.toFixed(2)} m`),
    card("Hauteur h / d", `${r.h_m.toFixed(2)} / ${r.d_m.toFixed(2)} m`),
    card("σ max sous la semelle", `${r.sigma_max_kPa} kPa`),
    card("Armatures // A", `${r.armatures.sens_A} (e ≈ ${r.armatures.espacement_A_cm} cm)`),
    card("Armatures // B", `${r.armatures.sens_B} (e ≈ ${r.armatures.espacement_B_cm} cm)`),
    card("As retenue", `${r.As_retenu_cm2} cm²`),
    card("Ancrage", `l_s = ${r.ancrage.ls_cm} cm, ${r.ancrage.crochets ? "avec" : "sans"} crochets`),
  );
  summary.append(cards);
  drawing.append(svgPlan(r, payload.poteau));

  for (const s of res.etapes) {
    const tr = body.insertRow();
    [s.id, s.formule, s.valeur, s.unite].forEach((val, i) => {
      const td = tr.insertCell();
      td.textContent = val;
      if (i === 2) td.className = "num";
    });
  }
  const notes = [...(res.avertissements || []), res.note].filter(Boolean);
  if (notes.length) { msg.className = "warn"; msg.textContent = notes.join(" "); }
}
