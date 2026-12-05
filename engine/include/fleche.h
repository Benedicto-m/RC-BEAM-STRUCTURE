#ifndef FLECHE_H
#define FLECHE_H
/* Fleche d'une poutre rectangulaire sur appuis simples, charge uniforme (BAEL 91, B.6.5,2).
 * Unites : m, kN/m, MPa, cm2 (aciers). */
typedef struct {
    double b, h, d, dp;      /* section (m), d = hauteur utile, dp = d' */
    double As, Asc;          /* sections reelles tendue / comprimee (cm2) */
    double fc28;             /* MPa */
    double L;                /* portee (m) */
    double gj, g, q;         /* kN/m : permanentes a la pose des cloisons, toutes permanentes, exploitation */
} FlecheIn;

typedef struct {
    double fgi, fgv, fji, fpi;   /* m */
    double delta_f, f_adm;       /* m */
    int    ok;                   /* delta_f <= f_adm */
} FlecheOut;

/* 0 si calcul effectue, -1 si donnees invalides */
int fleche_calculer(const FlecheIn *in, FlecheOut *out);
#endif
