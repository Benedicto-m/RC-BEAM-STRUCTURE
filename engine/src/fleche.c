#include "fleche.h"
#include <math.h>

#define N_ACIER 15.0

static double ft28(double fc28) { return 0.6 + 0.06 * fc28; }

/* Fleche au milieu d'une travee sur appuis simples : f = 5 M L^2 / (48 E I)
 * M en kN.m, E en MPa, I en m4 -> f en m. */
static double fleche_m(double M_kNm, double L, double E, double I)
{
    return 5.0 * (M_kNm / 1000.0) * L * L / (48.0 * E * I);
}

/* Fleches instantanee (fi) et differee (fv) pour un moment de service M. */
static void cas_de_charge(const FlecheIn *in, double M_kNm, double Ei, double Ev, double I0,
                          double *fi, double *fv)
{
    const double A = in->As / 1.0e4, C = in->Asc / 1.0e4, b = in->b, d = in->d, dp = in->dp;
    const double ft = ft28(in->fc28);

    /* section fissuree : axe neutre y1, inertie I1 */
    double B  = N_ACIER * (A + C), Cc = -N_ACIER * (C * dp + A * d);
    double y1 = (-B + sqrt(B * B - 4.0 * (b / 2.0) * Cc)) / b;
    double I1 = b * y1 * y1 * y1 / 3.0 + N_ACIER * C * (y1 - dp) * (y1 - dp)
              + N_ACIER * A * (d - y1) * (d - y1);
    double sigma_s = N_ACIER * (M_kNm / 1000.0) * (d - y1) / I1;       /* MPa */

    double rho = A / (b * d);
    double mu  = 1.0 - 1.75 * ft / (4.0 * rho * sigma_s + ft);
    if (mu < 0.0) mu = 0.0;
    double li = 0.05 * ft / ((2.0 + 3.0) * rho);                      /* b0 / b = 1 (rectangle) */
    double lv = 0.4 * li;
    double Ifi = 1.1 * I0 / (1.0 + li * mu);
    double Ifv = I0 / (1.0 + lv * mu);
    *fi = fleche_m(M_kNm, in->L, Ei, Ifi);
    *fv = fleche_m(M_kNm, in->L, Ev, Ifv);
}

int fleche_calculer(const FlecheIn *in, FlecheOut *out)
{
    if (in->b <= 0 || in->h <= 0 || in->d <= 0 || in->L <= 0 || in->As <= 0 || in->fc28 <= 0) return -1;

    const double A = in->As / 1.0e4, C = in->Asc / 1.0e4, b = in->b, h = in->h;
    const double Ei = 11000.0 * cbrt(in->fc28), Ev = Ei / 3.0;

    /* inertie de la section totale homogeneisee (n = 15) */
    double v1 = (b * h * h / 2.0 + N_ACIER * (A * in->d + C * in->dp)) / (b * h + N_ACIER * (A + C));
    double I0 = b * v1 * v1 * v1 / 3.0 + b * (h - v1) * (h - v1) * (h - v1) / 3.0
              + N_ACIER * A * (in->d - v1) * (in->d - v1) + N_ACIER * C * (v1 - in->dp) * (v1 - in->dp);

    const double L2 = in->L * in->L / 8.0;
    double Mj = in->gj * L2, Mg = in->g * L2, Mp = (in->g + in->q) * L2;
    double tmp;
    cas_de_charge(in, Mg, Ei, Ev, I0, &out->fgi, &out->fgv);
    cas_de_charge(in, Mj, Ei, Ev, I0, &out->fji, &tmp);
    cas_de_charge(in, Mp, Ei, Ev, I0, &out->fpi, &tmp);

    out->delta_f = out->fgv - out->fji + out->fpi - out->fgi;
    out->f_adm   = in->L <= 5.0 ? in->L / 500.0 : 0.005 + in->L / 1000.0;
    out->ok      = out->delta_f <= out->f_adm;
    return 0;
}
