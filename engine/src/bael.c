#include "bael.h"
#include "json_flat.h"
#include "semelle.h"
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

int bael_run(const char *json_in, char *json_out, size_t cap)
{
    Out o = { json_out, cap, 0, 0 };
    Err e;
    static JsonFlat j;                       /* static : evite une grosse pile */
    int rc = 0;

    if (!json_out || cap < 256) return 2;
    json_out[0] = '\0';

    if (jf_parse(json_in, &j) != 0) {
        set_err(&e, "JSON_INVALIDE", "", "Requete JSON invalide ou non supportee.");
        write_error(&o, &e);
        rc = 1;
    } else {
        const JfEntry *el = jf_find(&j, "element");
        if (!el || el->type != JF_STR) {
            set_err(&e, "CHAMP_MANQUANT", "element", "Champ 'element' obligatoire.");
            write_error(&o, &e); rc = 1;
        } else if (!strcmp(el->str, "semelle_isolee")) {
            SemelleIn in; static SemelleOut r;
            char warn[MAX_WARN][96]; int nw = 0;
            if (read_semelle(&j, &in, warn, &nw, &e) != 0) {
                write_error(&o, &e); rc = 1;
            } else {
                SemStatus st = semelle_isolee(&in, &r);
                if (st != SEM_OK) {
                    set_err(&e, st == SEM_ERR_SOL ? "SOL_INSUFFISANT" : "ARMATURES_IMPOSSIBLES", "", sem_message(st));
                    write_error(&o, &e); rc = 1;
                } else {
                    put(&o, "{\"schema\":%d,\"statut\":\"ok\",\"element\":\"semelle_isolee\",\"resultat\":{", SCHEMA);
                    put(&o, "\"A_m\":%.2f,\"B_m\":%.2f,\"h_m\":%.2f,\"d_m\":%.2f,\"sigma_max_kPa\":%.1f,", r.A, r.B, r.h, r.d, r.sigma_max);
                    put(&o, "\"As_ELU_cm2\":%.2f,\"As_ELS_cm2\":%.2f,\"As_retenu_cm2\":%.2f,", r.As_elu, r.As_els, r.As_req);
                    put(&o, "\"armatures\":{\"sens_A\":\"%dHA%d\",\"sens_B\":\"%dHA%d\",", r.nA.n, r.nA.phi_mm, r.nB.n, r.nB.phi_mm);
                    put(&o, "\"n_A\":%d,\"n_B\":%d,\"espacement_A_cm\":%.1f,\"espacement_B_cm\":%.1f},",
                        r.nA.n, r.nB.n, r.nA.espacement_m * 100, r.nB.espacement_m * 100);
                    put(&o, "\"ancrage\":{\"ls_cm\":%.0f,\"crochets\":%s}},\"etapes\":[", r.ls * 100, r.crochets ? "true" : "false");
                    for (int i = 0; i < r.n_etapes; i++)
                        put(&o, "%s{\"id\":\"%s\",\"formule\":\"%s\",\"valeur\":%.6g,\"unite\":\"%s\"}",
                            i ? "," : "", r.etapes[i].id, r.etapes[i].formule, r.etapes[i].valeur, r.etapes[i].unite);
                    put(&o, "],\"avertissements\":[");
                    for (int i = 0; i < nw; i++) put(&o, "%s\"%s\"", i ? "," : "", warn[i]);
                    put(&o, "],\"note\":\"Aide au calcul : resultats a verifier par un ingenieur avant execution.\"}");
                }
            }
        } else {
            set_err(&e, "ELEMENT_INCONNU", "element", "Element non supporte (disponible : semelle_isolee).");
            write_error(&o, &e); rc = 1;
        }
    }
    if (o.ovf) { snprintf(json_out, cap, "{\"schema\":1,\"statut\":\"erreur\",\"code\":\"SORTIE_TROP_GRANDE\",\"champ\":\"\",\"message\":\"Tampon de sortie insuffisant.\"}"); return 2; }
    return rc;
}
