import unittest

from app import create_app

VALID = {
    "schema": 1, "element": "semelle_isolee",
    "poteau": {"a_m": 0.30, "b_m": 0.30},
    "charges": {"G_kN": 600, "Q_kN": 250},
    "sol": {"sigma_sol_kPa": 200},
    "materiaux": {"fc28_MPa": 25, "fe_MPa": 400, "fissuration": "prejudiciable", "enrobage_m": 0.05},
}


class ApiTest(unittest.TestCase):
    def setUp(self):
        self.client = create_app().test_client()

    def test_exemple_reference(self):
        r = self.client.post("/api/calcul", json=VALID)
        self.assertEqual(r.status_code, 200)
        res = r.get_json()["resultat"]
        self.assertEqual((res["A_m"], res["B_m"], res["h_m"]), (2.2, 2.2, 0.55))
        self.assertEqual(res["armatures"]["sens_A"], "14HA14")
        self.assertFalse(res["ancrage"]["crochets"])
        self.assertAlmostEqual(res["As_ELS_cm2"], 20.02, places=2)

    def test_fissuration_tres_prejudiciable_donne_plus_d_acier(self):
        data = {**VALID, "materiaux": {**VALID["materiaux"], "fissuration": "tres_prejudiciable"}}
        r = self.client.post("/api/calcul", json=data).get_json()["resultat"]
        self.assertGreater(r["As_retenu_cm2"], 24)

    def test_champ_manquant(self):
        data = {k: v for k, v in VALID.items() if k != "sol"}
        r = self.client.post("/api/calcul", json=data)
        self.assertEqual(r.status_code, 400)
        self.assertEqual(r.get_json()["code"], "CHAMP_MANQUANT")

    def test_valeur_negative(self):
        data = {**VALID, "sol": {"sigma_sol_kPa": -5}}
        r = self.client.post("/api/calcul", json=data)
        self.assertEqual(r.status_code, 400)
        self.assertEqual(r.get_json()["code"], "VALEUR_INVALIDE")

    def test_corps_non_json(self):
        r = self.client.post("/api/calcul", data="abc", content_type="text/plain")
        self.assertEqual(r.status_code, 400)

    def test_element_inconnu(self):
        r = self.client.post("/api/calcul", json={**VALID, "element": "poutre"})
        self.assertEqual(r.get_json()["code"], "ELEMENT_INCONNU")

    def test_page_accueil(self):
        self.assertEqual(self.client.get("/").status_code, 200)


if __name__ == "__main__":
    unittest.main()
