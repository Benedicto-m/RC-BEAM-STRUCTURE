/** Appel de l'API Flask. Retourne toujours un objet JSON (meme en erreur reseau). */
export async function calculer(payload) {
  try {
    const res = await fetch("/api/calcul", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload),
    });
    return await res.json();
  } catch {
    return { statut: "erreur", code: "RESEAU", champ: "", message: "Serveur injoignable." };
  }
}
