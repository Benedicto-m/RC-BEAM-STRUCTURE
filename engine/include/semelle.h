#ifndef SEMELLE_H
#define SEMELLE_H
/* Semelle isolee centree, rectangulaire - BAEL 91, methode des bielles.
 * Unites : m, kN, kPa (sol), MPa (materiaux), cm2 (aciers). */
#define SEM_MAX_ETAPES 24

typedef enum { FISS_PREJUDICIABLE, FISS_TRES_PREJUDICIABLE } Fissuration;

typedef struct {
    double a, b;              /* poteau (m) */
    double G, Q;              /* kN */
    double sigma_sol;         /* kPa */
    double fc28, fe;          /* MPa */
    double enrobage;          /* m */
    Fissuration fiss;
} SemelleIn;

typedef struct {
    const char *id, *formule;
    double      valeur;
    const char *unite;
} Etape;

typedef struct { int n, phi_mm; double section_cm2, espacement_m; } Nappe;

typedef struct {
    double N_ser, N_u;
    double A, B, h, d;
    double sigma_max;                 /* kPa */
    double As_elu, As_els, As_req;    /* cm2 */
    double ls;                        /* m */
    int    crochets;
    Nappe  nA, nB;                    /* nappes // A et // B */
    Etape  etapes[SEM_MAX_ETAPES];
    int    n_etapes;
} SemelleOut;

typedef enum { SEM_OK = 0, SEM_ERR_SOL, SEM_ERR_ARMATURES } SemStatus;

SemStatus   semelle_isolee(const SemelleIn *in, SemelleOut *out);
const char *sem_message(SemStatus s);
#endif
