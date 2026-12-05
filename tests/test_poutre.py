import unittest

from app import create_app

BASE = {
    "schema": 1, "element": "poutre",
    "section": {"b_m": 0.25, "h_m": 0.50, "enrobage_m": 0.05},
    "chargement": {"type": "uniforme_appuis_simples", "L_m": 5, "g_kN_m": 15, "q_kN_m": 10,
                   "inclure_poids_propre": False},
    "materiaux": {"fc28_MPa": 25, "fe_MPa": 400, "fissuration": "prejudiciable"},
}


def post(client, data):
    r = client.post("/api/calcul", json=data)
    return r.status_code, r.get_json()


class PoutreTest(unittest.TestCase):
    def setUp(self):
        self.client = create_app().test_client()

    def test_flexion_simple_reference(self):
        """Valeurs verifiees a la main : Mu = 35,25 x 5^2 / 8 ; As_ELU = 7,68 cm2."""
        code, d = post(self.client, BASE)
        self.assertEqual(code, 200)
        s, f = d["resultat"]["sollicitations"], d["resultat"]["flexion"]
        self.assertAlmostEqual(s["Mu_kNm"], 110.16, places=2)
        self.assertAlmostEqual(s["Vu_kN"], 88.12, places=2)
        self.assertAlmostEqual(f["mu_bu"], 0.1536, places=4)
        self.assertAlmostEqual(f["As_ELU_cm2"], 7.68, places=2)
        self.assertFalse(f["armatures_comprimees"])

    def test_els_verifie_et_acier_suffisant(self):
        """Le choix final doit satisfaire l'ELS (recalcul independant : 8,60 et 180,2 MPa)."""
        _, d = post(self.client, BASE)
        r = d["resultat"]
        self.assertGreaterEqual(r["flexion"]["As_tendue_cm2"], r["flexion"]["As_ELU_cm2"])
        self.assertAlmostEqual(r["els"]["sigma_bc_MPa"], 8.6, delta=0.05)
        self.assertAlmostEqual(r["els"]["sigma_s_MPa"], 180.2, delta=0.3)
        self.assertLessEqual(r["els"]["sigma_s_MPa"], r["els"]["sigma_s_lim_MPa"])

    def test_tranchant(self):
        _, d = post(self.client, BASE)
        t = d["resultat"]["tranchant"]
        self.assertAlmostEqual(t["tau_u_MPa"], 0.783, places=3)
        self.assertAlmostEqual(t["tau_lim_MPa"], 2.5, places=2)
        self.assertEqual(t["cadres"], "HA8")
        self.assertEqual(t["St_cm"], 40)

    def test_double_armature(self):
        data = {**BASE, "section": {"b_m": 0.40, "h_m": 0.35, "enrobage_m": 0.05},
                "chargement": {"type": "sollicitations", "Mu_kNm": 250, "Mser_kNm": 120, "Vu_kN": 100}}
        code, d = post(self.client, data)
        self.assertEqual(code, 200)
        f = d["resultat"]["flexion"]
        self.assertTrue(f["armatures_comprimees"])
        self.assertAlmostEqual(f["mu_bu"], 0.4902, places=4)
        self.assertGreaterEqual(f["As_tendue_cm2"], 31.9)      # As ELU calcule a la main
        self.assertGreaterEqual(f["As_comprimee_cm2"], 5.78)
        self.assertFalse(d["resultat"]["fleche"]["evaluee"])

    def test_cisaillement_trop_eleve(self):
        data = {**BASE, "section": {"b_m": 0.25, "h_m": 0.40, "enrobage_m": 0.05},
                "chargement": {"type": "sollicitations", "Mu_kNm": 60, "Mser_kNm": 40, "Vu_kN": 300}}
        code, d = post(self.client, data)
        self.assertEqual(code, 400)
        self.assertEqual(d["code"], "TRANCHANT_NON_VERIFIE")

    def test_els_section_insuffisante(self):
        data = {**BASE, "section": {"b_m": 0.40, "h_m": 0.35, "enrobage_m": 0.05},
                "chargement": {"type": "sollicitations", "Mu_kNm": 250, "Mser_kNm": 180, "Vu_kN": 100}}
        code, d = post(self.client, data)
        self.assertEqual(code, 400)
        self.assertEqual(d["code"], "ELS_NON_VERIFIE")

    def test_fissuration_tres_prejudiciable_plus_severe(self):
        data = {**BASE, "materiaux": {**BASE["materiaux"], "fissuration": "tres_prejudiciable"}}
        _, d = post(self.client, data)
        self.assertAlmostEqual(d["resultat"]["els"]["sigma_s_lim_MPa"], 161.3, places=1)

    def test_poids_propre_augmente_le_moment(self):
        data = {**BASE, "chargement": {**BASE["chargement"], "inclure_poids_propre": True}}
        _, d = post(self.client, data)
        self.assertAlmostEqual(d["resultat"]["sollicitations"]["Mu_kNm"],
                               (1.35 * (15 + 0.25 * 0.5 * 25) + 1.5 * 10) * 25 / 8, places=1)

    def test_champs_invalides(self):
        data = {**BASE, "section": {"b_m": -1, "h_m": 0.5, "enrobage_m": 0.05}}
        code, d = post(self.client, data)
        self.assertEqual((code, d["code"], d["champ"]), (400, "VALEUR_INVALIDE", "section.b_m"))
        data = {**BASE, "chargement": {"type": "autre"}}
        self.assertEqual(post(self.client, data)[1]["code"], "VALEUR_INVALIDE")

    def test_enrobage_incoherent(self):
        data = {**BASE, "section": {"b_m": 0.25, "h_m": 0.20, "enrobage_m": 0.15}}
        code, d = post(self.client, data)
        self.assertEqual((code, d["code"]), (400, "DOMAINE_INVALIDE"))

    def test_fleche_calculee_et_verifiee(self):
        """Controle independant : delta_f = 8,02 mm (f_gv - f_ji + f_pi - f_gi), limite 10 mm."""
        data = {**BASE, "section": {"b_m": 0.25, "h_m": 0.40, "enrobage_m": 0.05},
                "chargement": {"type": "uniforme_appuis_simples", "L_m": 5, "g_kN_m": 8, "q_kN_m": 6,
                               "inclure_poids_propre": True, "gj_kN_m": 3}}
        code, d = post(self.client, data)
        self.assertEqual(code, 200)
        fl = d["resultat"]["fleche"]
        self.assertFalse(fl["dispense_de_calcul"])
        self.assertTrue(fl["calculee"])
        self.assertAlmostEqual(fl["delta_f_mm"], 8.02, delta=0.05)
        self.assertEqual(fl["f_adm_mm"], 10.0)
        self.assertTrue(fl["verifiee"])

    def test_fleche_non_verifiee_et_avertissement_gj(self):
        data = {**BASE, "section": {"b_m": 0.25, "h_m": 0.35, "enrobage_m": 0.05},
                "chargement": {"type": "uniforme_appuis_simples", "L_m": 5, "g_kN_m": 16, "q_kN_m": 8}}
        _, d = post(self.client, data)
        self.assertFalse(d["resultat"]["fleche"]["verifiee"])
        self.assertTrue(any("gj" in w for w in d["avertissements"]))

    def test_fleche_non_calculee_si_dispensee(self):
        _, d = post(self.client, BASE)
        fl = d["resultat"]["fleche"]
        self.assertTrue(fl["dispense_de_calcul"])
        self.assertNotIn("calculee", fl)


if __name__ == "__main__":
    unittest.main()
