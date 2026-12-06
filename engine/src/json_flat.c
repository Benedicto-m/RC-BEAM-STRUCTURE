#include "json_flat.h"
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DEPTH 8

typedef struct {
    const char *p;
    JsonFlat *out;
} P;

static void ws(P *s) {
    while (isspace((unsigned char)*s->p)) {
        s->p++;
    }
}

static int parse_string(P *s, char *dst, size_t cap) {
    size_t n = 0;

    if (*s->p != '"') return -1;
    s->p++;

    while (*s->p && *s->p != '"') {
        char c = *s->p++;
        if (c == '\\') {
            c = *s->p++;
            switch (c) {
                case 'n':  c = '\n'; break;
                case 't':  c = '\t'; break;
                case '"':
                case '\\':
                case '/':  break;
                default:   return -1; /* \u non supporté */
            }
        }
        if (n + 1 >= cap) return -1;
        dst[n++] = c;
    }

    if (*s->p != '"') return -1;
    s->p++;
    dst[n] = '\0';
    return 0;
}

static JfEntry *add(P *s, const char *key) {
    if (s->out->n >= JF_MAX || strlen(key) >= JF_KEYLEN) {
        return NULL;
    }
    JfEntry *e = &s->out->e[s->out->n++];
    memset(e, 0, sizeof *e);
    strcpy(e->key, key);
    return e;
}

static int parse_value(P *s, const char *path, int depth);

static int parse_object(P *s, const char *prefix, int depth) {
    if (depth > MAX_DEPTH) return -1;
    s->p++; /* '{' */
    ws(s);

    if (*s->p == '}') {
        s->p++;
        return 0;
    }

    for (;;) {
        char key[JF_KEYLEN], path[JF_KEYLEN];

        ws(s);
        if (parse_string(s, key, sizeof key) != 0) return -1;
        ws(s);
        if (*s->p++ != ':') return -1;

        if (prefix[0]) {
            if (strlen(prefix) + 1 + strlen(key) >= sizeof path) return -1;
            strcpy(path, prefix);
            strcat(path, ".");
            strcat(path, key);
        } else {
            strcpy(path, key);
        }

        if (parse_value(s, path, depth + 1) != 0) return -1;
        ws(s);

        if (*s->p == ',') {
            s->p++;
            continue;
        }
        if (*s->p == '}') {
            s->p++;
            return 0;
        }
        return -1;
    }
}

static int parse_value(P *s, const char *path, int depth) {
    ws(s);
    char c = *s->p;

    if (c == '{') {
        return parse_object(s, path, depth);
    }
    if (c == '"') {
        JfEntry *e = add(s, path);
        if (!e) return -1;
        e->type = JF_STR;
        return parse_string(s, e->str, sizeof e->str);
    }
    if (c == '-' || isdigit((unsigned char)c)) {
        char *end;
        double v = strtod(s->p, &end);
        if (end == s->p || !isfinite(v)) return -1;
        JfEntry *e = add(s, path);
        if (!e) return -1;
        e->type = JF_NUM;
        e->num = v;
        s->p = end;
        return 0;
    }
    if (strncmp(s->p, "true", 4) == 0 || strncmp(s->p, "false", 5) == 0) {
        JfEntry *e = add(s, path);
        if (!e) return -1;
        e->type = JF_BOOL;
        e->num = (c == 't');
        s->p += (c == 't') ? 4 : 5;
        return 0;
    }
    if (strncmp(s->p, "null", 4) == 0) {
        s->p += 4;
        return 0;
    }

    return -1; /* tableaux et reste : non supportés */
}

int jf_parse(const char *text, JsonFlat *out) {
    P s = { text, out };
    out->n = 0;

    if (!text) return -1;
    ws(&s);
    if (*s.p != '{') return -1;
    if (parse_object(&s, "", 0) != 0) return -1;
    ws(&s);

    return *s.p == '\0' ? 0 : -1;
}

const JfEntry *jf_find(const JsonFlat *j, const char *key) {
    for (int i = 0; i < j->n; i++) {
        if (strcmp(j->e[i].key, key) == 0) {
            return &j->e[i];
        }
    }
    return NULL;
}
