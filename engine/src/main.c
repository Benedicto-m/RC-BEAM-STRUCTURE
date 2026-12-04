/* CLI : lit un JSON sur stdin, ecrit le JSON de resultat sur stdout. */
#include "bael.h"
#include <stdio.h>
#include <string.h>

#define MAX_IN  16384
#define MAX_OUT 65536

int main(void)
{
    static char in[MAX_IN + 1], out[MAX_OUT];
    size_t n = fread(in, 1, MAX_IN + 1, stdin);
    if (n > MAX_IN) {
        puts("{\"schema\":1,\"statut\":\"erreur\",\"code\":\"REQUETE_TROP_GRANDE\",\"champ\":\"\",\"message\":\"Requete trop volumineuse.\"}");
        return 1;
    }
    in[n] = '\0';
    int rc = bael_run(in, out, sizeof out);
    puts(out);
    return rc;
}
