#include "poutre.h"
#include "fleche.h"
#include <math.h>

#define GAMMA_B          1.5
#define GAMMA_S          1.15
#define ES_MPA           200000.0
#define PI               3.14159265358979
#define POIDS_VOLUMIQUE  25.0        /* kN/m3 */
#define N_PHI            7
#define PHI_DEBUT        1           /* on commence à HA12 */
#define N_MAX_LIT        6           /* barres max sur un lit */
#define COUV             0.03        /* enrobage latéral (m) */
#define PHI_CADRE_HYP    0.008       /* hypothèse cadre pour la largeur disponible */
#define EH_MIN           0.0375      /* 1,5 x Cg, Cg = 25 mm */
#define COEF_ACIER_ELS   1.03
#define MAX_ITER         80
#define N_ACIER          15.0

static const int PHI_MM[N_PHI] = { 10, 12, 14, 16, 20, 25, 32 };

static double max2(double x, double y) { return x > y ? x : y; }
static double min2(double x, double y) { return x < y ? x : y; }

static double ft28(double fc28)      { return 0.6 + 0.06 * fc28; }
static double aire_cm2(int phi)      { return PI * phi * phi / 4.0 / 100.0; }

static void step(PoutreOut *o, const char *id, const char *formule, double v, const char *u)
{
    if (o->n_etapes >= POU_MAX_ETAPES)
        return;

    Etape *e = &o->etapes[o->n_etapes++];
    e->id      = id;
    e->formule = formule;
    e->valeur  = v;
    e->unite   = u;
}

const char *pou_message(PouStatus s)
{
    switch (s) {
    case POU_OK:            return "OK";
    case POU_ERR_DOMAINE:   return "Donnees hors du domaine de calcul (enrobage trop grand, section incoherente).";
    case POU_ERR_ARMATURES: return "Armatures impossibles a disposer sur un lit : augmenter b, ou prevoir plusieurs lits.";
    case POU_ERR_ELS:       return "Contrainte du beton a l'ELS depassee : augmenter la section (h ou b).";
    case POU_ERR_TRANCHANT: return "Cisaillement trop eleve : augmenter la section (b ou h).";
    }
    return "Erreur inconnue.";
}

/* Lit de section minimale >= As : n barres de phi, + n2 barres d'un diamètre inférieur,
 * au plus N_MAX_LIT barres, sur une seule file (largeur disponible = b). */
static int choisir_barres(double As_cm2, double b, Barres *out)
{
    double best   = 1e30;
    int    trouve = 0;

    for (int ia = PHI_DEBUT; ia < N_PHI; ia++) {
        int    pa = PHI_MM[ia];
        double aa = aire_cm2(pa);
        double pm = pa / 1000.0;
        double eh = max2(pm, EH_MIN);

        int nmax = (int)floor((b - 2.0 * (COUV + PHI_CADRE_HYP) + eh) / (pm + eh) + 1e-9);
        if (nmax > N_MAX_LIT)
            nmax = N_MAX_LIT;

        for (int n1 = 1; n1 <= nmax; n1++) {
            for (int ib = ia; ib >= PHI_DEBUT && ib >= ia - 2; ib--) {   /* diamètres voisins */
                double ab = aire_cm2(PHI_MM[ib]);

                for (int n2 = (ib == ia ? 0 : 1); n1 + n2 <= nmax; n2++) {
                    if (n1 + n2 < 2)
                        continue;

                    double area = n1 * aa + n2 * ab;
                    if (area >= As_cm2 - 1e-9 && area < best - 1e-9) {
                        best   = area;
                        trouve = 1;
                        out->n           = n1;
                        out->phi_mm      = pa;
                        out->n2          = n2;
                        out->phi2_mm     = n2 ? PHI_MM[ib] : 0;
                        out->section_cm2 = area;
                    }
                    if (ib == ia)
                        break;       /* un seul diamètre : n2 = 0 uniquement */
                }
            }
        }
        if (trouve)
            break;                     /* plus petit diamètre principal possible */
    }
    return trouve ? 0 : -1;
}

/* Section fissurée, n = 15. M en kN.m, aciers en cm2. */
static void els_check(double b, double d, double dp,
                      double Ast_cm2, double Asc_cm2, double Mser_kNm,
                      double *y, double *sbc, double *ss)
{
    double Ast = Ast_cm2 / 1.0e4;
    double Asc = Asc_cm2 / 1.0e4;
    double M   = Mser_kNm / 1000.0;

    double B  = N_ACIER * (Asc + Ast);
    double C  = -N_ACIER * (Asc * dp + Ast * d);
    double y1 = (-B + sqrt(B * B - 4.0 * (b / 2.0) * C)) / b;

    double I = b * y1 * y1 * y1 / 3.0
             + N_ACIER * Asc * (y1 - dp) * (y1 - dp)
             + N_ACIER * Ast * (d - y1) * (d - y1);

    *y   = y1;
    *sbc = M * y1 / I;
    *ss  = N_ACIER * M * (d - y1) / I;
}

PouStatus poutre_flexion_tranchant(const PoutreIn *in, PoutreOut *r)
{
    const double b  = in->b;
    const double h  = in->h;
    const double dp = in->enrobage;
    const double d  = h - dp;
    const double ft = ft28(in->fc28);

    r->n_etapes      = 0;
    r->comprimee     = 0;
    r->fleche_evaluee = 0;
    r->fleche_ok     = 0;
    r->d             = d;

    if (d <= 0.0 || dp >= 0.5 * h)
        return POU_ERR_DOMAINE;
    step(r, "d", "h - enrobage", d, "m");

    /* ---- Sollicitations ---- */
    if (in->uniforme) {
        double g = in->g;
        if (in->poids_propre) {
            double pp = b * h * POIDS_VOLUMIQUE;
            step(r, "g_poids_propre", "b h 25", pp, "kN/m");
            g += pp;
        }

        double pu = 1.35 * g + 1.5 * in->q;
        double ps = g + in->q;

        r->Mu   = pu * in->L * in->L / 8.0;
        r->Mser = ps * in->L * in->L / 8.0;
        r->Vu   = pu * in->L / 2.0;

        step(r, "p_u",   "1,35 g + 1,5 q", pu, "kN/m");
        step(r, "p_ser", "g + q",          ps, "kN/m");
        step(r, "Mu",    "p_u L^2 / 8",    r->Mu,   "kN.m");
        step(r, "Mser",  "p_ser L^2 / 8",  r->Mser, "kN.m");
        step(r, "Vu",    "p_u L / 2",      r->Vu,   "kN");
    } else {
        r->Mu   = in->Mu;
        r->Mser = in->Mser;
        r->Vu   = in->Vu;
    }

    /* ---- Flexion ELU ---- */
    const double fbu   = 0.85 * in->fc28 / GAMMA_B;
    const double sst   = in->fe / GAMMA_S;
    const double eps_l = sst / ES_MPA;
    const double al    = 3.5e-3 / (3.5e-3 + eps_l);
    const double mul   = 0.8 * al * (1.0 - 0.4 * al);
    const double Mu_MN = r->Mu / 1000.0;
    const double mu    = Mu_MN / (b * d * d * fbu);

    double As_u;
    double Asc_u = 0.0;

    r->mu_bu = mu;
    r->mu_l  = mul;

    step(r, "fbu",  "0,85 fc28 / 1,5",                              fbu, "MPa");
    step(r, "mu_bu","Mu / (b d^2 fbu)",                             mu,  "");
    step(r, "mu_l", "0,8 al (1 - 0,4 al), al = 3,5/(3,5 + 1000 eps_l)", mul, "");

    if (mu <= mul) {
        double alpha = 1.25 * (1.0 - sqrt(1.0 - 2.0 * mu));
        double z     = d * (1.0 - 0.4 * alpha);
        As_u = Mu_MN / (z * sst) * 1.0e4;

        step(r, "alpha", "1,25 (1 - racine(1 - 2 mu_bu))", alpha, "");
        step(r, "z",     "d (1 - 0,4 alpha)",              z,     "m");
    } else {
        if (dp >= al * d)
            return POU_ERR_DOMAINE;

        double Mrl = mul * b * d * d * fbu;
        double dM  = Mu_MN - Mrl;
        double zl  = d * (1.0 - 0.4 * al);
        double esc = 3.5e-3 * (al * d - dp) / (al * d);
        double ssc = esc >= eps_l ? sst : ES_MPA * esc;

        As_u  = (Mrl / (zl * sst) + dM / ((d - dp) * sst)) * 1.0e4;
        Asc_u = dM / ((d - dp) * ssc) * 1.0e4;
        r->comprimee = 1;

        step(r, "M_rl",     "mu_l b d^2 fbu",                              Mrl * 1000.0, "kN.m");
        step(r, "dM",       "Mu - M_rl",                                   dM  * 1000.0, "kN.m");
        step(r, "sigma_sc", "fe/1,15 si eps_sc >= eps_l, sinon Es eps_sc", ssc,          "MPa");
        step(r, "Asc_ELU",  "dM / ((d - d') sigma_sc)",                    Asc_u,        "cm2");
    }

    r->As_elu = As_u;
    r->As_min = 0.23 * b * d * ft / in->fe * 1.0e4;

    step(r, "As_ELU", "Mu / (z fe/1,15)",        As_u,      "cm2");
    step(r, "As_min", "0,23 b d ft28 / fe",      r->As_min, "cm2");

    if (r->comprimee && choisir_barres(Asc_u, b, &r->comp) != 0)
        return POU_ERR_ARMATURES;
    const double Asc_reel = r->comprimee ? r->comp.section_cm2 : 0.0;

    /* ---- ELS : on augmente As jusqu'à vérifier les contraintes limites ---- */
    double sl = min2(2.0 / 3.0 * in->fe, 110.0 * sqrt(1.6 * ft));
    if (in->fiss == FISS_TRES_PREJUDICIABLE)
        sl *= 0.8;
    if (in->fiss == FISS_PEU_PREJUDICIABLE)
        sl = in->fe;       /* pas de limitation de sigma_s */

    r->sigma_bc_lim = 0.6 * in->fc28;
    r->sigma_s_lim  = sl;

    step(r, "sigma_bc_lim", "0,6 fc28", r->sigma_bc_lim, "MPa");
    step(r, "sigma_s_lim",
         "min(2/3 fe ; 110 racine(1,6 ft28)) [x0,8 TP] ; fe si peu prejudiciable",
         sl, "MPa");

    double As_try = max2(As_u, r->As_min);
    int    ok     = 0;

    for (int it = 0; it < MAX_ITER; it++) {
        if (choisir_barres(As_try, b, &r->tendue) != 0) {
            return (it > 0 && r->sigma_bc > r->sigma_bc_lim)
                   ? POU_ERR_ELS
                   : POU_ERR_ARMATURES;
        }

        els_check(b, d, dp,
                  r->tendue.section_cm2, Asc_reel, r->Mser,
                  &r->y1, &r->sigma_bc, &r->sigma_s);

        if (r->sigma_bc <= r->sigma_bc_lim && r->sigma_s <= sl) {
            ok = 1;
            break;
        }
        As_try = r->tendue.section_cm2 * COEF_ACIER_ELS;
    }

    if (!ok)
        return POU_ERR_ELS;

    step(r, "As_retenue", "section reelle des barres, verifiee a l'ELS", r->tendue.section_cm2, "cm2");
    step(r, "y1",        "axe neutre ELS : b y^2/2 + 15 (A + A')y - 15 (A d + A' d') = 0", r->y1, "m");
    step(r, "sigma_bc",  "Mser y1 / I",                     r->sigma_bc, "MPa");
    step(r, "sigma_s",   "15 Mser (d - y1) / I",            r->sigma_s,  "MPa");

    /* ---- Effort tranchant (cadres droits, flexion simple, sans reprise de bétonnage) ---- */
    r->tau_u   = r->Vu / 1000.0 / (b * d);
    r->tau_lim = (in->fiss == FISS_PEU_PREJUDICIABLE)
                 ? min2(0.2  * in->fc28 / GAMMA_B, 5.0)
                 : min2(0.15 * in->fc28 / GAMMA_B, 4.0);

    step(r, "tau_u",   "Vu / (b d)", r->tau_u, "MPa");
    step(r, "tau_lim", "min(0,2 fc28/1,5 ; 5) ou min(0,15 fc28/1,5 ; 4)", r->tau_lim, "MPa");

    if (r->tau_u > r->tau_lim)
        return POU_ERR_TRANCHANT;

    double phi_l = (double)(r->tendue.n2 ? r->tendue.phi2_mm : r->tendue.phi_mm);
    if (r->comprimee) {
        double pc = (double)(r->comp.n2 ? r->comp.phi2_mm : r->comp.phi_mm);
        if (pc < phi_l)
            phi_l = pc;
    }

    double phit_max  = min2(min2(h / 35.0, b / 10.0), phi_l / 1000.0);
    r->phi_cadre     = phit_max >= 0.008 ? 8 : 6;

    step(r, "phi_t_max", "min(h/35 ; b/10 ; phi_l)", phit_max * 1000.0, "mm");

    double At     = 2.0 * aire_cm2(r->phi_cadre) / 1.0e4;   /* m2, 2 branches */
    r->At_cm2     = At * 1.0e4;
    double ftt    = min2(ft, 3.3);
    double St1    = 1e9;

    if (r->tau_u > 0.3 * ftt)
        St1 = At * 0.9 * in->fe / (GAMMA_S * b * (r->tau_u - 0.3 * ftt));

    double St2     = At * in->fe / (0.4 * b);
    r->St_max      = min2(0.9 * d, 0.40);
    double St      = floor(min2(min2(St1, St2), r->St_max) * 100.0 + 1e-9) / 100.0;

    step(r, "St_calcul",      "At 0,9 fe / (1,15 b (tau_u - 0,3 ft28))", St1 > 1e8 ? 0.0 : St1, "m");
    step(r, "St_min_armature","At fe / (0,4 b)",                        St2,        "m");
    step(r, "St_max",         "min(0,9 d ; 0,40 m)",                    r->St_max,  "m");

    if (St < 0.05)
        return POU_ERR_TRANCHANT;
    r->St = St;

    /* ---- Flèche : conditions de dispense de calcul (travée sur appuis simples) ---- */
    if (in->uniforme) {
        r->fleche_evaluee = 1;
        r->h_sur_L        = h / in->L;
        r->rho            = r->tendue.section_cm2 / 1.0e4 / (b * d);
        r->rho_lim        = 4.2 / in->fe;
        r->fleche_ok      = (r->h_sur_L >= 1.0 / 16.0)
                         && (r->h_sur_L >= 0.1)
                         && (r->rho <= r->rho_lim);

        step(r, "h_sur_L", "h / L (>= 1/16 et >= Mt/(10 M0) = 1/10)", r->h_sur_L, "");
        step(r, "rho",     "As / (b d) (<= 4,2 / fe)",                r->rho,     "");

        r->fleche_calculee = 0;
        if (!r->fleche_ok) {                   /* pas de dispense : calcul de la flèche */
            FlecheIn  fi;
            FlecheOut fo;
            double pp    = in->poids_propre ? b * h * POIDS_VOLUMIQUE : 0.0;
            double g_tot = in->g + pp;
            double gj    = in->has_gj ? in->gj + pp : g_tot;
            if (gj > g_tot)
                gj = g_tot;

            fi.b    = b;
            fi.h    = h;
            fi.d    = d;
            fi.dp   = dp;
            fi.As   = r->tendue.section_cm2;
            fi.Asc  = r->comprimee ? r->comp.section_cm2 : 0.0;
            fi.fc28 = in->fc28;
            fi.L    = in->L;
            fi.gj   = gj;
            fi.g    = g_tot;
            fi.q    = in->q;

            if (fleche_calculer(&fi, &fo) == 0) {
                r->fleche_calculee = 1;
                r->delta_f         = fo.delta_f;
                r->f_adm           = fo.f_adm;
                r->fleche_calc_ok  = fo.ok;

                step(r, "f_gi",    "instantanee, charges permanentes",           fo.fgi,    "m");
                step(r, "f_gv",    "differee, charges permanentes",             fo.fgv,    "m");
                step(r, "f_ji",    "instantanee, permanentes a la pose des cloisons", fo.fji, "m");
                step(r, "f_pi",    "instantanee, g + q",                        fo.fpi,    "m");
                step(r, "delta_f", "f_gv - f_ji + f_pi - f_gi",                 fo.delta_f,"m");
                step(r, "f_adm",   "L/500 si L <= 5 m, sinon 0,5 cm + L/1000",  fo.f_adm,  "m");
            }
        }
    }

    return POU_OK;
}