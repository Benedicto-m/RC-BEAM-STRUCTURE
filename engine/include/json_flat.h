#ifndef JSON_FLAT_H
#define JSON_FLAT_H
// Mini-lecteur JSON : aplatit les objets imbriques en chemins ("poteau.a_m").
 // Gere : objets, nombres, chaines, booleens, null. Tableaux non geres (erreur). //
#define JF_MAX    64
#define JF_KEYLEN 64
#define JF_STRLEN 48

typedef enum { JF_NUM, JF_STR, JF_BOOL } JfType;

typedef struct {
    char   key[JF_KEYLEN];
    JfType type;
    double num;
    char   str[JF_STRLEN];
} JfEntry;

typedef struct { JfEntry e[JF_MAX]; int n; } JsonFlat;

// 0 = ok, -1 = JSON invalide ou non supporte //
int jf_parse(const char *text, JsonFlat *out);
const JfEntry *jf_find(const JsonFlat *j, const char *key);
#endif
