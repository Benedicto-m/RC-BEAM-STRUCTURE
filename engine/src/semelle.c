#include "semelle.h"
#include <math.h>

#define GAMMA_S          1.15
#define GAMMA_BETON_ARME 25.0
#define MAJORATION_PP    1.10
#define PAS_ARRONDI      0.05
#define ESPACEMENT_MIN   0.15
#define ESPACEMENT_MAX   0.25
#define MAX_ITER         200
#define NB_DIAMETRES     6
#define PI               3.14159265358979

static const int DIAMETRES_MM[NB_DIAMETRES] = { 10, 12, 14, 16, 20, 25 };

static double arrondi_sup(double x, double pas) { return ceil(x / pas - 1e-9) * pas; }
static double max2(double x, double y) { return x > y ? x : y; }
static double ft28(double fc28) { return 0.6 + 0.06 * fc28; }
static double sigma_s_elu(const SemelleIn *in) { return in->fe / GAMMA_S; }



static double sigma_s_els(const SemelleIn *in)
{
    double s = fmin(2.0 / 3.0 * in->fe, 110.0 * sqrt(1.6 * ft28(in->fc28)));
    return in->fiss == FISS_TRES_PREJUDICIABLE ? 0.8 * s : s;
}

/* N en kN, longueurs en m, sigma en MPa -> cm2 */
static double section_bielles(double N, double A, double a, double d, double sig)
{
    return (N / 1000.0) * (A - a) / (8.0 * d * sig) * 1.0e4;
}

static void step(SemelleOut *o, const char *id, const char *formule, double v, const char *u)
{
    if (o->n_etapes >= SEM_MAX_ETAPES) return;
    Etape *e = &o->etapes[o->n_etapes++];
    e->id = id; e->formule = formule; e->valeur = v; e->unite = u;
}



static SemStatus choisir_nappe(double As, double L, double enrobage, Nappe *out)
{
    for (int i = 0; i < NB_DIAMETRES; i++) {
        int    phi  = DIAMETRES_MM[i];
        double aire = PI * phi * phi / 4.0 / 100.0;
        int    n    = (int)ceil(As / aire - 1e-9);
        if (n < 2) n = 2;
        double esp = (L - 2.0 * enrobage) / (n - 1);
        if (esp >= ESPACEMENT_MIN && esp <= ESPACEMENT_MAX) {
            out->n = n; out->phi_mm = phi;
            out->section_cm2 = n * aire; out->espacement_m = esp;
            return SEM_OK;
        }
    }
    return SEM_ERR_ARMATURES;
}



const char *sem_message(SemStatus s)
{
    switch (s) {
    case SEM_OK:            return "OK";
    case SEM_ERR_SOL:       return "Contrainte au sol depassee, meme apres agrandissement.";
    case SEM_ERR_ARMATURES: return "Aucune disposition de barres convenable (espacement 15 a 25 cm).";
    }
    return "Erreur inconnue.";
}

SemStatus semelle_isolee(const SemelleIn *in, SemelleOut *r)
{
    r->n_etapes = 0;

    r->N_ser = in->G + in->Q;
    r->N_u   = 1.35 * in->G + 1.5 * in->Q;
    step(r, "N_ser", "G + Q", r->N_ser, "kN");
    step(r, "N_u", "1,35 G + 1,5 Q", r->N_u, "kN");

    double S = MAJORATION_PP * r->N_ser / in->sigma_sol;
    double k = in->a / in->b;
    step(r, "S_min", "1,10 N_ser / sigma_sol", S, "m2");
    r->B = arrondi_sup(sqrt(S / k), PAS_ARRONDI);
    r->A = arrondi_sup(k * sqrt(S / k), PAS_ARRONDI);

    r->d = arrondi_sup(max2((r->A - in->a) / 4.0, (r->B - in->b) / 4.0), PAS_ARRONDI);
    r->h = r->d + in->enrobage;

    int ok = 0;
    for (int it = 0; it < MAX_ITER; it++) {
        double pp = r->A * r->B * r->h * GAMMA_BETON_ARME;
        r->sigma_max = (r->N_ser + pp) / (r->A * r->B);
        if (r->sigma_max <= in->sigma_sol) { ok = 1; break; }
        r->A += PAS_ARRONDI; r->B += PAS_ARRONDI;
        r->d = arrondi_sup(max2((r->A - in->a) / 4.0, (r->B - in->b) / 4.0), PAS_ARRONDI);
        r->h = r->d + in->enrobage;
    }
    if (!ok) return SEM_ERR_SOL;
    step(r, "A", "arrondi 5 cm, A/B = a/b", r->A, "m");
    step(r, "B", "arrondi 5 cm, A/B = a/b", r->B, "m");
    step(r, "d", "max((A-a)/4 ; (B-b)/4), arrondi 5 cm (semelle rigide)", r->d, "m");
    step(r, "h", "d + enrobage", r->h, "m");
    step(r, "sigma_max", "(N_ser + poids propre) / (A B)", r->sigma_max, "kPa");

    double s_elu = sigma_s_elu(in), s_els = sigma_s_els(in);
    step(r, "sigma_s_ELU", "fe / 1,15", s_elu, "MPa");
    step(r, "sigma_s_ELS", "min(2/3 fe ; 110 racine(1,6 ft28)) [x0,8 si tres prejudiciable]", s_els, "MPa");

    r->As_elu = section_bielles(r->N_u,   r->A, in->a, r->d, s_elu);
    r->As_els = section_bielles(r->N_ser, r->A, in->a, r->d, s_els);
    r->As_req = max2(r->As_elu, r->As_els);
    step(r, "As_ELU", "N_u (A-a) / (8 d sigma_s)", r->As_elu, "cm2");
    step(r, "As_ELS", "N_ser (A-a) / (8 d sigma_s)", r->As_els, "cm2");
    step(r, "As_retenu", "max(As_ELU ; As_ELS)", r->As_req, "cm2");

    SemStatus st = choisir_nappe(r->As_req, r->B, in->enrobage, &r->nA);
    if (st != SEM_OK) return st;
    double AsB = max2(section_bielles(r->N_u,   r->B, in->b, r->d, s_elu),
                      section_bielles(r->N_ser, r->B, in->b, r->d, s_els));
    st = choisir_nappe(AsB, r->A, in->enrobage, &r->nB);
    if (st != SEM_OK) return st;

    double tau_s = 0.6 * 1.5 * 1.5 * ft28(in->fc28);
    r->ls = (r->nA.phi_mm / 1000.0) * in->fe / (4.0 * tau_s);
    r->crochets = r->ls > r->A / 4.0;
    step(r, "tau_s", "0,6 psi_s^2 ft28, psi_s = 1,5", tau_s, "MPa");
    step(r, "l_s", "phi fe / (4 tau_s)", r->ls, "m");
    return SEM_OK;
}
