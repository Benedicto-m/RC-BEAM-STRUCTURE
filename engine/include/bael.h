#ifndef BAEL_H
#define BAEL_H
#include <stddef.h>
/* Point d'entree unique du moteur.
 * json_in : requete JSON (chaine terminee par 0). json_out : tampon fourni par l'appelant.
 * Retour : 0 = succes, 1 = erreur de donnees ou de calcul (JSON d'erreur ecrit),
 *          2 = erreur interne (tampon trop petit). */
int bael_run(const char *json_in, char *json_out, size_t cap);
#endif
