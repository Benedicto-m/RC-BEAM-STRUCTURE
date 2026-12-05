#ifndef COMMON_H
#define COMMON_H
typedef enum { FISS_PEU_PREJUDICIABLE, FISS_PREJUDICIABLE, FISS_TRES_PREJUDICIABLE } Fissuration;

/* Une etape de calcul, tracee dans le JSON de sortie (chaines litterales, sans guillemets). */
typedef struct {
    const char *id, *formule;
    double      valeur;
    const char *unite;
} Etape;
#endif
