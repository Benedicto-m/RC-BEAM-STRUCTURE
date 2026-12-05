#include "bael.h"
#include "json_flat.h"
#include "semelle.h"
#include "poutre.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define SCHEMA 1
#define MAX_WARN 4

typedef struct { char *p; size_t cap, len; int ovf; } Out;
typedef struct { char code[24]; char champ[JF_KEYLEN]; char msg[160]; } Err;

static void put(Out *o, const char *fmt, ...)
{
    va_list ap;
    if (o->ovf) return;
    va_start(ap, fmt);
    int r = vsnprintf(o->p + o->len, o->cap - o->len, fmt, ap);
    va_end(ap);
    if (r < 0 || (size_t)r >= o->cap - o->len) o->ovf = 1; else o->len += (size_t)r;
}

static void set_err(Err *e, const char *code, const char *champ, const char *msg)
{
    snprintf(e->code, sizeof e->code, "%s", code);
    snprintf(e->champ, sizeof e->champ, "%s", champ);
    snprintf(e->msg, sizeof e->msg, "%s", msg);
}

static void write_error(Out *o, const Err *e)
{
    put(o, "{\"schema\":%d,\"statut\":\"erreur\",\"code\":\"%s\",\"champ\":\"%s\",\"message\":\"%s\"}",
        SCHEMA, e->code, e->champ, e->msg);
}

/* Lecture d'un nombre obligatoire dans ]min, 1e7] ou [min, 1e7] */
static int need_num(const JsonFlat *j, const char *key, double min, int incl, double *v, Err *e)
{
    const JfEntry *f = jf_find(j, key);
    if (!f)                { set_err(e, "CHAMP_MANQUANT", key, "Champ obligatoire absent."); return -1; }
    if (f->type != JF_NUM) { set_err(e, "TYPE_INVALIDE", key, "Un nombre est attendu."); return -1; }
    if (f->num > 1e7 || (incl ? f->num < min : f->num <= min)) {
        set_err(e, "VALEUR_INVALIDE", key, incl ? "Valeur hors domaine (doit etre >= minimum)."
                                                : "Valeur hors domaine (doit etre > 0).");
        return -1;
    }
    *v = f->num;
    return 0;
}

static int read_semelle(const JsonFlat *j, SemelleIn *in, char warn[][96], int *nw, Err *e)
{
    const JfEntry *f;
    if (need_num(j, "poteau.a_m", 0, 0, &in->a, e) || need_num(j, "poteau.b_m", 0, 0, &in->b, e) ||
        need_num(j, "charges.G_kN", 0, 1, &in->G, e) || need_num(j, "charges.Q_kN", 0, 1, &in->Q, e) ||
        need_num(j, "sol.sigma_sol_kPa", 0, 0, &in->sigma_sol, e) ||
        need_num(j, "materiaux.fc28_MPa", 0, 0, &in->fc28, e) ||
        need_num(j, "materiaux.fe_MPa", 0, 0, &in->fe, e) ||
        need_num(j, "materiaux.enrobage_m", 0, 0, &in->enrobage, e))
        return -1;
    if (in->G + in->Q <= 0) { set_err(e, "VALEUR_INVALIDE", "charges", "G + Q doit etre > 0."); return -1; }

    f = jf_find(j, "materiaux.fissuration");
    if (!f || f->type != JF_STR) { set_err(e, "CHAMP_MANQUANT", "materiaux.fissuration", "Chaine attendue."); return -1; }
    if (!strcmp(f->str, "prejudiciable"))            in->fiss = FISS_PREJUDICIABLE;
    else if (!strcmp(f->str, "tres_prejudiciable"))  in->fiss = FISS_TRES_PREJUDICIABLE;
    else { set_err(e, "VALEUR_INVALIDE", "materiaux.fissuration", "Valeurs : prejudiciable | tres_prejudiciable."); return -1; }

    *nw = 0;
    if ((in->fc28 < 16 || in->fc28 > 40) && *nw < MAX_WARN)
        snprintf(warn[(*nw)++], 96, "fc28 hors de la plage usuelle 16 a 40 MPa.");
    if (in->fe != 400 && in->fe != 500 && *nw < MAX_WARN)
        snprintf(warn[(*nw)++], 96, "fe different de 400 ou 500 MPa : verifier la nuance d'acier.");
    return 0;
}

static int read_poutre(const JsonFlat *j, PoutreIn *in, char warn[][96], int *nw, Err *e)
{
    const JfEntry *f;
    if (need_num(j, "section.b_m", 0, 0, &in->b, e) || need_num(j, "section.h_m", 0, 0, &in->h, e) ||
        need_num(j, "section.enrobage_m", 0, 0, &in->enrobage, e) ||
        need_num(j, "materiaux.fc28_MPa", 0, 0, &in->fc28, e) ||
        need_num(j, "materiaux.fe_MPa", 0, 0, &in->fe, e))
        return -1;

    f = jf_find(j, "materiaux.fissuration");
    if (!f || f->type != JF_STR) { set_err(e, "CHAMP_MANQUANT", "materiaux.fissuration", "Chaine attendue."); return -1; }
    if (!strcmp(f->str, "peu_prejudiciable"))        in->fiss = FISS_PEU_PREJUDICIABLE;
    else if (!strcmp(f->str, "prejudiciable"))       in->fiss = FISS_PREJUDICIABLE;
    else if (!strcmp(f->str, "tres_prejudiciable"))  in->fiss = FISS_TRES_PREJUDICIABLE;
    else { set_err(e, "VALEUR_INVALIDE", "materiaux.fissuration", "Valeurs : peu_prejudiciable | prejudiciable | tres_prejudiciable."); return -1; }

    f = jf_find(j, "chargement.type");
    if (!f || f->type != JF_STR) { set_err(e, "CHAMP_MANQUANT", "chargement.type", "Chaine attendue."); return -1; }
    if (!strcmp(f->str, "uniforme_appuis_simples")) {
        const JfEntry *pp;
        in->uniforme = 1;
        if (need_num(j, "chargement.L_m", 0, 0, &in->L, e) || need_num(j, "chargement.g_kN_m", 0, 1, &in->g, e) ||
            need_num(j, "chargement.q_kN_m", 0, 1, &in->q, e))
            return -1;
        pp = jf_find(j, "chargement.inclure_poids_propre");
        in->poids_propre = (pp && pp->type == JF_BOOL && pp->num != 0);
        {
            const JfEntry *gjf = jf_find(j, "chargement.gj_kN_m");     /* optionnel */
            in->has_gj = (gjf && gjf->type == JF_NUM && gjf->num >= 0 && gjf->num <= 1e7);
            in->gj = in->has_gj ? gjf->num : 0.0;
        }
        if (in->g + in->q <= 0 && !in->poids_propre) {
            set_err(e, "VALEUR_INVALIDE", "chargement", "g + q doit etre > 0 (ou inclure le poids propre).");
            return -1;
        }
    } else if (!strcmp(f->str, "sollicitations")) {
        in->uniforme = 0;
        if (need_num(j, "chargement.Mu_kNm", 0, 1, &in->Mu, e) || need_num(j, "chargement.Mser_kNm", 0, 1, &in->Mser, e) ||
            need_num(j, "chargement.Vu_kN", 0, 1, &in->Vu, e))
            return -1;
    } else {
        set_err(e, "VALEUR_INVALIDE", "chargement.type", "Valeurs : uniforme_appuis_simples | sollicitations.");
        return -1;
    }

    *nw = 0;
    if ((in->fc28 < 16 || in->fc28 > 40) && *nw < MAX_WARN)
        snprintf(warn[(*nw)++], 96, "fc28 hors de la plage usuelle 16 a 40 MPa.");
    if (in->fe != 400 && in->fe != 500 && *nw < MAX_WARN)
        snprintf(warn[(*nw)++], 96, "fe different de 400 ou 500 MPa : verifier la nuance d'acier.");
    return 0;
}

static void label_barres(char *buf, size_t n, const Barres *x)
{
    if (x->n2) snprintf(buf, n, "%dHA%d+%dHA%d", x->n, x->phi_mm, x->n2, x->phi2_mm);
    else       snprintf(buf, n, "%dHA%d", x->n, x->phi_mm);
}

static void put_groupes(Out *o, const Barres *x)
{
    put(o, "[{\"n\":%d,\"phi_mm\":%d}", x->n, x->phi_mm);
    if (x->n2) put(o, ",{\"n\":%d,\"phi_mm\":%d}", x->n2, x->phi2_mm);
    put(o, "]");
}

static void write_poutre(Out *o, const PoutreOut *r, const PoutreIn *in, char warn[][96], int nw)
{
    char lbl[40];
    put(o, "{\"schema\":%d,\"statut\":\"ok\",\"element\":\"poutre\",\"resultat\":{", SCHEMA);
    put(o, "\"sollicitations\":{\"Mu_kNm\":%.2f,\"Mser_kNm\":%.2f,\"Vu_kN\":%.2f},", r->Mu, r->Mser, r->Vu);
    put(o, "\"section\":{\"b_m\":%.3f,\"h_m\":%.3f,\"d_m\":%.3f},", in->b, in->h, r->d);
    put(o, "\"flexion\":{\"mu_bu\":%.4f,\"mu_l\":%.4f,\"armatures_comprimees\":%s,", r->mu_bu, r->mu_l, r->comprimee ? "true" : "false");
    put(o, "\"As_ELU_cm2\":%.2f,\"As_min_cm2\":%.2f,\"As_tendue_cm2\":%.2f,", r->As_elu, r->As_min, r->tendue.section_cm2);
    label_barres(lbl, sizeof lbl, &r->tendue);
    put(o, "\"tendue\":\"%s\",\"tendue_groupes\":", lbl);
    put_groupes(o, &r->tendue);
    if (r->comprimee) {
        label_barres(lbl, sizeof lbl, &r->comp);
        put(o, ",\"As_comprimee_cm2\":%.2f,\"comprimee\":\"%s\",\"comprimee_groupes\":", r->comp.section_cm2, lbl);
        put_groupes(o, &r->comp);
        put(o, "},");
    } else {
        put(o, ",\"As_comprimee_cm2\":0,\"comprimee\":null,\"comprimee_groupes\":[]},");
    }
    put(o, "\"els\":{\"sigma_bc_MPa\":%.2f,\"sigma_bc_lim_MPa\":%.2f,\"sigma_s_MPa\":%.1f,\"sigma_s_lim_MPa\":%.1f,\"y1_m\":%.3f,\"verifie\":true},",
        r->sigma_bc, r->sigma_bc_lim, r->sigma_s, r->sigma_s_lim, r->y1);
    put(o, "\"tranchant\":{\"tau_u_MPa\":%.3f,\"tau_lim_MPa\":%.2f,\"cadres\":\"HA%d\",\"At_cm2\":%.2f,\"St_cm\":%.0f,\"St_max_cm\":%.1f},",
        r->tau_u, r->tau_lim, r->phi_cadre, r->At_cm2, r->St * 100, r->St_max * 100);
    if (r->fleche_evaluee) {
        put(o, "\"fleche\":{\"evaluee\":true,\"h_sur_L\":%.4f,\"rho\":%.5f,\"rho_lim\":%.5f,\"dispense_de_calcul\":%s",
            r->h_sur_L, r->rho, r->rho_lim, r->fleche_ok ? "true" : "false");
        if (r->fleche_calculee)
            put(o, ",\"calculee\":true,\"delta_f_mm\":%.2f,\"f_adm_mm\":%.2f,\"verifiee\":%s",
                r->delta_f * 1000.0, r->f_adm * 1000.0, r->fleche_calc_ok ? "true" : "false");
        put(o, "}},");
    } else
        put(o, "\"fleche\":{\"evaluee\":false}},");
    put(o, "\"etapes\":[");
    for (int i = 0; i < r->n_etapes; i++)
        put(o, "%s{\"id\":\"%s\",\"formule\":\"%s\",\"valeur\":%.6g,\"unite\":\"%s\"}",
            i ? "," : "", r->etapes[i].id, r->etapes[i].formule, r->etapes[i].valeur, r->etapes[i].unite);
    put(o, "],\"avertissements\":[");
    for (int i = 0; i < nw; i++) put(o, "%s\"%s\"", i ? "," : "", warn[i]);
    put(o, "],\"note\":\"Aide au calcul : resultats a verifier par un ingenieur avant execution. Premier cadre a St/2 du nu d'appui ; fleche non calculee si les conditions de dispense ne sont pas remplies ; torsion, section en T et flexion composee non traitees.\"}");
}


/* ------------------------------------------------------------------------- */
/* Codes de retour                                                           */
/* ------------------------------------------------------------------------- */
enum {
    RC_OK        = 0,   /* succès                                   */
    RC_ERREUR    = 1,   /* erreur métier, JSON d'erreur écrit       */
    RC_TECHNIQUE = 2    /* erreur technique (buffer, paramètres)    */
};

/* Taille minimale du buffer de sortie */
#define CAP_MIN 256

/* ------------------------------------------------------------------------- */
/* Helpers internes                                                          */
/* ------------------------------------------------------------------------- */

/* Écrit une erreur métier dans le buffer de sortie. Retourne RC_ERREUR. */
static int fail(Out *o, const char *code, const char *champ, const char *msg)
{
    Err e;
    set_err(&e, code, champ, msg);
    write_error(o, &e);
    return RC_ERREUR;
}

/* Écrit une erreur technique (buffer insuffisant). */
static int fail_buffer(char *json_out, size_t cap)
{
    snprintf(json_out, cap,
             "{\"schema\":1,\"statut\":\"erreur\","
             "\"code\":\"SORTIE_TROP_GRANDE\",\"champ\":\"\","
             "\"message\":\"Tampon de sortie insuffisant.\"}");
    return RC_TECHNIQUE;
}

/* ------------------------------------------------------------------------- */
/* Traitement : semelle isolée                                               */
/* ------------------------------------------------------------------------- */
static int run_semelle(const JsonFlat *j, Out *o)
{
    SemelleIn  in;
    static SemelleOut r;            /* static : évite une grosse pile */
    char warn[MAX_WARN][96];
    int  nw = 0;
    Err  e;

    if (read_semelle(j, &in, warn, &nw, &e) != 0) {
        write_error(o, &e);
        return RC_ERREUR;
    }

    SemStatus st = semelle_isolee(&in, &r);
    if (st != SEM_OK) {
        const char *code = (st == SEM_ERR_SOL)
                         ? "SOL_INSUFFISANT"
                         : "ARMATURES_IMPOSSIBLES";
        return fail(o, code, "", sem_message(st));
    }

    /* --- Sérialisation du résultat --- */
    put(o, "{\"schema\":%d,\"statut\":\"ok\","
           "\"element\":\"semelle_isolee\",\"resultat\":{", SCHEMA);
    put(o, "\"A_m\":%.2f,\"B_m\":%.2f,\"h_m\":%.2f,\"d_m\":%.2f,"
           "\"sigma_max_kPa\":%.1f,",
        r.A, r.B, r.h, r.d, r.sigma_max);
    put(o, "\"As_ELU_cm2\":%.2f,\"As_ELS_cm2\":%.2f,"
           "\"As_retenu_cm2\":%.2f,",
        r.As_elu, r.As_els, r.As_req);
    put(o, "\"armatures\":{\"sens_A\":\"%dHA%d\",\"sens_B\":\"%dHA%d\",",
        r.nA.n, r.nA.phi_mm, r.nB.n, r.nB.phi_mm);
    put(o, "\"n_A\":%d,\"n_B\":%d,"
           "\"espacement_A_cm\":%.1f,\"espacement_B_cm\":%.1f},",
        r.nA.n, r.nB.n,
        r.nA.espacement_m * 100, r.nB.espacement_m * 100);
    put(o, "\"ancrage\":{\"ls_cm\":%.0f,\"crochets\":%s}},\"etapes\":[",
        r.ls * 100, r.crochets ? "true" : "false");

    for (int i = 0; i < r.n_etapes; i++) {
        put(o, "%s{\"id\":\"%s\",\"formule\":\"%s\","
               "\"valeur\":%.6g,\"unite\":\"%s\"}",
            i ? "," : "",
            r.etapes[i].id, r.etapes[i].formule,
            r.etapes[i].valeur, r.etapes[i].unite);
    }

    put(o, "],\"avertissements\":[");
    for (int i = 0; i < nw; i++)
        put(o, "%s\"%s\"", i ? "," : "", warn[i]);
    put(o, "],\"note\":\"Aide au calcul : resultats a verifier "
           "par un ingenieur avant execution.\"}");

    return RC_OK;
}

/* ------------------------------------------------------------------------- */
/* Traitement : poutre                                                       */
/* ------------------------------------------------------------------------- */

/* Ajoute un avertissement si de la place reste disponible. */
static void add_warn(char warn[MAX_WARN][96], int *nw, const char *fmt, double arg)
{
    if (*nw < MAX_WARN)
        snprintf(warn[(*nw)++], 96, fmt, arg);
}

static int run_poutre(const JsonFlat *j, Out *o)
{
    PoutreIn  pin;
    static PoutreOut pr;
    char warn[MAX_WARN][96];
    int  nw = 0;
    Err  e;

    if (read_poutre(j, &pin, warn, &nw, &e) != 0) {
        write_error(o, &e);
        return RC_ERREUR;
    }

    PouStatus st = poutre_flexion_tranchant(&pin, &pr);
    if (st != POU_OK) {
        const char *code =
            (st == POU_ERR_DOMAINE)   ? "DOMAINE_INVALIDE"        :
            (st == POU_ERR_ARMATURES) ? "ARMATURES_IMPOSSIBLES"   :
            (st == POU_ERR_ELS)       ? "ELS_NON_VERIFIE"         :
                                        "TRANCHANT_NON_VERIFIE";
        return fail(o, code, "", pou_message(st));
    }

    /* Cohérence enrobage / barres : le centre des armatures doit être
       >= 3 cm + cadre + phi/2 */
    double phimax = pr.tendue.phi_mm;
    if (pr.comprimee && pr.comp.phi_mm > phimax)
        phimax = pr.comp.phi_mm;
    double cmin = 0.03 + pr.phi_cadre / 1000.0 + phimax / 2000.0;
    if (pin.enrobage + 1e-9 < cmin)
        add_warn(warn, &nw,
                 "enrobage (centre des armatures) < %.1f cm : verifier d.",
                 cmin * 100.0);

    /* Flèche calculée sans charge de cloisons fournie */
    if (pr.fleche_calculee && !pin.has_gj)
        add_warn(warn, &nw,
                 "gj non fourni : pris egal a g. "
                 "Si cloisons posees apres, saisir gj < g.", 0.0);

    write_poutre(o, &pr, &pin, warn, nw);
    return RC_OK;
}

/* ------------------------------------------------------------------------- */
/* Point d'entrée                                                            */
/* ------------------------------------------------------------------------- */
int bael_run(const char *json_in, char *json_out, size_t cap)
{
    if (!json_out || cap < CAP_MIN)
        return RC_TECHNIQUE;

    json_out[0] = '\0';

    Out o = { json_out, cap, 0, 0 };
    static JsonFlat j;

    if (jf_parse(json_in, &j) != 0)
        return fail(&o, "JSON_INVALIDE", "",
                    "Requete JSON invalide ou non supportee.");

    const JfEntry *el = jf_find(&j, "element");
    if (!el || el->type != JF_STR)
        return fail(&o, "CHAMP_MANQUANT", "element",
                    "Champ 'element' obligatoire.");

    int rc;
    if (strcmp(el->str, "semelle_isolee") == 0)
        rc = run_semelle(&j, &o);
    else if (strcmp(el->str, "poutre") == 0)
        rc = run_poutre(&j, &o);
    else
        rc = fail(&o, "ELEMENT_INCONNU", "element",
                  "Element non supporte (disponibles : "
                  "semelle_isolee, poutre).");

    if (o.ovf)
        return fail_buffer(json_out, cap);

    return rc;
}
