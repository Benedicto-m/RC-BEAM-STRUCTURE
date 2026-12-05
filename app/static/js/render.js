const $ = (id) => document.getElementById(id);
const NS = "http://www.w3.org/2000/svg";

function card(k, v, state) {
  const div = document.createElement("div");
  div.className = "card";
  const kk = document.createElement("div"); kk.className = "k"; kk.textContent = k;
  const vv = document.createElement("div"); vv.className = "v" + (state ? " " + state : ""); vv.textContent = v;
  div.append(kk, vv);
  return div;
}

function svgEl(svg, tag, attrs) {
  const el = document.createElementNS(NS, tag);
  for (const [a, v] of Object.entries(attrs)) el.setAttribute(a, v);
  svg.appendChild(el);
  return el;
}

function newSvg(label) {
  const svg = document.createElementNS(NS, "svg");
  svg.setAttribute("viewBox", "0 0 300 300");
  svg.setAttribute("role", "img");
  svg.setAttribute("aria-label", label);
  return svg;
}

/* ---------- Semelle : plan ---------- */
function svgSemelle(r, poteau) {
  const size = 300, pad = 20;
  const k = (size - 2 * pad) / Math.max(r.A_m, r.B_m);
  const w = r.A_m * k, h = r.B_m * k, x0 = (size - w) / 2, y0 = (size - h) / 2;
  const svg = newSvg("Plan de la semelle avec ses armatures");
  svgEl(svg, "rect", { class: "outline", x: x0, y: y0, width: w, height: h });
  const enr = 0.05 * k;
  const lines = (n, horizontal) => {
    const len = horizontal ? h : w;
    for (let i = 0; i < n; i++) {
      const t = enr + (i * (len - 2 * enr)) / Math.max(n - 1, 1);
      if (horizontal) svgEl(svg, "line", { class: "bar", x1: x0 + enr, x2: x0 + w - enr, y1: y0 + t, y2: y0 + t });
      else svgEl(svg, "line", { class: "bar", y1: y0 + enr, y2: y0 + h - enr, x1: x0 + t, x2: x0 + t });
    }
  };
  lines(r.armatures.n_A, true);
  lines(r.armatures.n_B, false);
  const pw = poteau.a_m * k, ph = poteau.b_m * k;
  svgEl(svg, "rect", { class: "column", x: (size - pw) / 2, y: (size - ph) / 2, width: pw, height: ph });
  return svg;
}

/* ---------- Poutre : coupe transversale ---------- */
function barPositions(groupes, x0, x1) {
  const dia = groupes.flatMap((g) => Array(g.n).fill(g.phi_mm)).sort((a, b) => b - a);
  const n = dia.length, order = [];
  for (let i = 0, j = n - 1; i <= j; i++, j--) { order.push(i); if (i !== j) order.push(j); }
  const placed = new Array(n);
  order.forEach((pos, idx) => { placed[pos] = dia[idx]; });   // grands diametres aux extremites
  return placed.map((phi, i) => ({ phi, x: n === 1 ? (x0 + x1) / 2 : x0 + (i * (x1 - x0)) / (n - 1) }));
}

function svgPoutre(res, sect) {
  const size = 300, pad = 30;
  const k = (size - 2 * pad) / Math.max(sect.b_m, sect.h_m);
  const w = sect.b_m * k, h = sect.h_m * k, x0 = (size - w) / 2, y0 = (size - h) / 2;
  const svg = newSvg("Coupe de la poutre avec armatures et cadre");
  svgEl(svg, "rect", { class: "outline", x: x0, y: y0, width: w, height: h });
  const c = 0.03 * k;                                       // enrobage du cadre
  svgEl(svg, "rect", { class: "stirrup", x: x0 + c, y: y0 + c, width: w - 2 * c, height: h - 2 * c, rx: 4 });
  const enr = (res.section.h_m - res.section.d_m) * k;      // face -> centre des armatures
  const phiCadre = Number(res.tranchant.cadres.replace("HA", "")) / 1000 * k;
  const margin = c + phiCadre;
  const drawRow = (groupes, y) => {
    const dia0 = Math.max(...groupes.map((g) => g.phi_mm)) / 2000 * k;
    for (const p of barPositions(groupes, x0 + margin + dia0, x0 + w - margin - dia0))
      svgEl(svg, "circle", { class: "rebar", cx: p.x, cy: y, r: Math.max(p.phi / 2000 * k, 2) });
  };
  drawRow(res.flexion.tendue_groupes, y0 + h - enr);
  if (res.flexion.comprimee_groupes.length) drawRow(res.flexion.comprimee_groupes, y0 + enr);
  return svg;
}

function check(ok) { return ok ? "✔" : "✘"; }

/* ---------- Affichage ---------- */
function showCards(cards) {
  const wrap = document.createElement("div");
  wrap.className = "cards";
  wrap.append(...cards);
  $("summary").append(wrap);
}

function renderSemelle(res, payload) {
  const r = res.resultat;
  showCards([
    card("Semelle A × B", `${r.A_m.toFixed(2)} × ${r.B_m.toFixed(2)} m`),
    card("Hauteur h / d", `${r.h_m.toFixed(2)} / ${r.d_m.toFixed(2)} m`),
    card("σ max sous la semelle", `${r.sigma_max_kPa} kPa`),
    card("Armatures // A", `${r.armatures.sens_A} (e ≈ ${r.armatures.espacement_A_cm} cm)`),
    card("Armatures // B", `${r.armatures.sens_B} (e ≈ ${r.armatures.espacement_B_cm} cm)`),
    card("As retenue", `${r.As_retenu_cm2} cm²`),
    card("Ancrage", `l_s = ${r.ancrage.ls_cm} cm, ${r.ancrage.crochets ? "avec" : "sans"} crochets`),
  ]);
  $("drawing").append(svgSemelle(r, payload.poteau));
}

function renderPoutre(res) {
  const r = res.resultat, f = r.flexion, e = r.els, t = r.tranchant, fl = r.fleche;
  const cards = [
    card("Sollicitations", `Mu = ${r.sollicitations.Mu_kNm} kN·m · Vu = ${r.sollicitations.Vu_kN} kN`),
    card("Section b × h (d)", `${r.section.b_m} × ${r.section.h_m} m (d = ${r.section.d_m})`),
    card("Armatures tendues", `${f.tendue} (${f.As_tendue_cm2} cm²)`),
    card("Armatures comprimées", f.comprimee ? `${f.comprimee} (${f.As_comprimee_cm2} cm²)` : "aucune"),
    card("μbu / μl", `${f.mu_bu} / ${f.mu_l}`),
    card("σbc ELS", `${e.sigma_bc_MPa} ≤ ${e.sigma_bc_lim_MPa} MPa ${check(true)}`, "ok"),
    card("σs ELS", `${e.sigma_s_MPa} ≤ ${e.sigma_s_lim_MPa} MPa ${check(true)}`, "ok"),
    card("τu", `${t.tau_u_MPa} ≤ ${t.tau_lim_MPa} MPa ${check(true)}`, "ok"),
    card("Cadres", `${t.cadres}, St = ${t.St_cm} cm (max ${t.St_max_cm} cm)`),
  ];
  if (fl.evaluee && fl.dispense_de_calcul)
    cards.push(card("Flèche", "Dispensée de calcul ✔", "ok"));
  else if (fl.evaluee && fl.calculee)
    cards.push(card("Flèche Δf / admissible", `${fl.delta_f_mm} / ${fl.f_adm_mm} mm ${fl.verifiee ? "✔" : "✘"}`,
                    fl.verifiee ? "ok" : "bad"));
  else if (fl.evaluee)
    cards.push(card("Flèche", "Calcul impossible", "bad"));
  else cards.push(card("Flèche", "non évaluée (sollicitations données)"));
  showCards(cards);
  $("drawing").append(svgPoutre(r, r.section));
}

export function render(res, payload) {
  $("output").hidden = false;
  const msg = $("message"), body = $("steps").tBodies[0];
  $("summary").replaceChildren(); $("drawing").replaceChildren(); body.replaceChildren();
  msg.className = ""; msg.replaceChildren();

  if (res.statut !== "ok") {
    msg.className = "error";
    msg.textContent = `${res.message || "Erreur."}${res.champ ? " (champ : " + res.champ + ")" : ""}`;
    $("export").hidden = true;
    return;
  }
  $("export").hidden = false;
  if (res.element === "poutre") renderPoutre(res);
  else renderSemelle(res, payload);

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
