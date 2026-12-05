#ifndef POUTRE_H
#define POUTRE_H
/* Poutre rectangulaire en flexion simple + effort tranchant - BAEL 91.
 * Unites : m, kN, kN.m, kN/m, MPa, cm2 (aciers). */
#include "common.h"
#define POU_MAX_ETAPES 40

/* Un lit : n barres de phi_mm, plus eventuellement n2 barres de phi2_mm (phi2 < phi). */
typedef struct { int n, phi_mm, n2, phi2_mm; double section_cm2; } Barres;

typedef struct {
    double b, h;              /* section (m) */
    double enrobage;          /* face -> centre des armatures (m), d = h - enrobage, d' = enrobage */
    double fc28, fe;          /* MPa */
    Fissuration fiss;
    int    uniforme;          /* 1 : travee sur appuis simples, charge uniforme ; 0 : sollicitations donnees */
    double L, g, q;           /* m, kN/m, kN/m (mode uniforme) */
    int    poids_propre;      /* 1 : ajoute b*h*25 a g */
    double Mu, Mser, Vu;      /* kN.m, kN.m, kN (mode sollicitations) */
    double gj; int has_gj;    /* g_j : permanentes a la pose des cloisons (optionnel) */
} PoutreIn;

typedef struct {
    double Mu, Mser, Vu, d;
    double mu_bu, mu_l;
    int    comprimee;                     /* armatures comprimees necessaires */
    double As_elu, As_min;                /* cm2 */
    Barres tendue, comp;
    double y1, sigma_bc, sigma_bc_lim, sigma_s, sigma_s_lim;   /* ELS, MPa, y1 en m */
    double tau_u, tau_lim;                /* MPa */
    int    phi_cadre;                     /* mm */
    double At_cm2, St, St_max;            /* m */
    int    fleche_evaluee, fleche_ok;
    double h_sur_L, rho, rho_lim;
    int    fleche_calculee, fleche_calc_ok;   /* calcul complet effectue si non dispense */
    double delta_f, f_adm;                    /* m */
    Etape  etapes[POU_MAX_ETAPES];
    int    n_etapes;
} PoutreOut;

typedef enum {
    POU_OK = 0, POU_ERR_DOMAINE, POU_ERR_ARMATURES, POU_ERR_ELS, POU_ERR_TRANCHANT
} PouStatus;

PouStatus   poutre_flexion_tranchant(const PoutreIn *in, PoutreOut *out);
const char *pou_message(PouStatus s);
#endif
