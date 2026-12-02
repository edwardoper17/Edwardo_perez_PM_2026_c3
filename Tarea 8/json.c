#include "json.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sb_init(StrBuf *sb) {
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
}

void sb_free(StrBuf *sb) {
    free(sb->data);
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
}

static void sb_reserve(StrBuf *sb, size_t need) {
    if (sb->cap >= need) return;
    size_t nc = sb->cap ? sb->cap * 2 : 64;
    while (nc < need) nc *= 2;
    char *nd = (char *)realloc(sb->data, nc);
    if (!nd) return;
    sb->data = nd;
    sb->cap = nc;
}

static void sb_putc(StrBuf *sb, char c) {
    sb_reserve(sb, sb->len + 2);
    if (!sb->data) return;
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
}

void sb_append(StrBuf *sb, const char *s) {
    size_t n = strlen(s);
    sb_reserve(sb, sb->len + n + 1);
    if (!sb->data) return;
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
}

void sb_appendf(StrBuf *sb, const char *fmt, ...) {
    va_list ap;
    char tmp[512];
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if ((size_t)n < sizeof(tmp)) {
        sb_append(sb, tmp);
        return;
    }
    char *big = (char *)malloc((size_t)n + 1);
    if (!big) return;
    va_start(ap, fmt);
    vsnprintf(big, (size_t)n + 1, fmt, ap);
    va_end(ap);
    sb_append(sb, big);
    free(big);
}

void sb_append_json_string(StrBuf *sb, const char *s) {
    sb_putc(sb, '"');
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        switch (c) {
            case '"': sb_append(sb, "\\\""); break;
            case '\\': sb_append(sb, "\\\\"); break;
            case '\n': sb_append(sb, "\\n"); break;
            case '\r': sb_append(sb, "\\r"); break;
            case '\t': sb_append(sb, "\\t"); break;
            default:
                if (c < 0x20) sb_appendf(sb, "\\u%04x", (unsigned)c);
                else sb_putc(sb, (char)c);
        }
    }
    sb_putc(sb, '"');
}

typedef struct {
    const char *s;
    size_t i;
} Parser;

static char *dupstr_local(const char *s) {
    size_t n = strlen(s) + 1;
    char *d = (char *)malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

static void skip_ws(Parser *p) {
    while (p->s[p->i] && isspace((unsigned char)p->s[p->i])) p->i++;
}

static JValue *new_value(JType t) {
    JValue *v = (JValue *)calloc(1, sizeof(JValue));
    if (v) v->type = t;
    return v;
}

static char *parse_string(Parser *p) {
    if (p->s[p->i] != '"') return NULL;
    p->i++;
    StrBuf sb;
    sb_init(&sb);
    while (p->s[p->i] && p->s[p->i] != '"') {
        char c = p->s[p->i++];
        if (c == '\\') {
            char e = p->s[p->i++];
            switch (e) {
                case '"': sb_putc(&sb, '"'); break;
                case '\\': sb_putc(&sb, '\\'); break;
                case '/': sb_putc(&sb, '/'); break;
                case 'b': sb_putc(&sb, '\b'); break;
                case 'f': sb_putc(&sb, '\f'); break;
                case 'n': sb_putc(&sb, '\n'); break;
                case 'r': sb_putc(&sb, '\r'); break;
                case 't': sb_putc(&sb, '\t'); break;
                case 'u': {
                    unsigned int cp = 0;
                    int k;
                    for (k = 0; k < 4 && p->s[p->i]; k++) {
                        char h = p->s[p->i++];
                        cp <<= 4;
                        if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                        else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                    }
                    if (cp < 0x80) {
                        sb_putc(&sb, (char)cp);
                    } else if (cp < 0x800) {
                        sb_putc(&sb, (char)(0xC0 | (cp >> 6)));
                        sb_putc(&sb, (char)(0x80 | (cp & 0x3F)));
                    } else {
                        sb_putc(&sb, (char)(0xE0 | (cp >> 12)));
                        sb_putc(&sb, (char)(0x80 | ((cp >> 6) & 0x3F)));
                        sb_putc(&sb, (char)(0x80 | (cp & 0x3F)));
                    }
                    break;
                }
                default: break;
            }
        } else {
            sb_putc(&sb, c);
        }
    }
    if (p->s[p->i] == '"') p->i++;
    if (!sb.data) return dupstr_local("");
    return sb.data;
}

static JValue *parse_value(Parser *p);

static JValue *parse_array(Parser *p) {
    JValue *v = new_value(JARR);
    if (!v) return NULL;
    p->i++;
    skip_ws(p);
    if (p->s[p->i] == ']') {
        p->i++;
        return v;
    }
    for (;;) {
        JValue *item = parse_value(p);
        if (!item) {
            json_free(v);
            return NULL;
        }
        JValue **ni = (JValue **)realloc(v->items, sizeof(JValue *) * (size_t)(v->count + 1));
        if (!ni) {
            json_free(item);
            json_free(v);
            return NULL;
        }
        v->items = ni;
        v->items[v->count++] = item;
        skip_ws(p);
        if (p->s[p->i] == ',') {
            p->i++;
            continue;
        }
        if (p->s[p->i] == ']') {
            p->i++;
            break;
        }
        json_free(v);
        return NULL;
    }
    return v;
}

static JValue *parse_object(Parser *p) {
    JValue *v = new_value(JOBJ);
    if (!v) return NULL;
    p->i++;
    skip_ws(p);
    if (p->s[p->i] == '}') {
        p->i++;
        return v;
    }
    for (;;) {
        skip_ws(p);
        char *key = parse_string(p);
        if (!key) {
            json_free(v);
            return NULL;
        }
        skip_ws(p);
        if (p->s[p->i] != ':') {
            free(key);
            json_free(v);
            return NULL;
        }
        p->i++;
        JValue *val = parse_value(p);
        if (!val) {
            free(key);
            json_free(v);
            return NULL;
        }
        JMember *m = (JMember *)malloc(sizeof(JMember));
        if (!m) {
            free(key);
            json_free(val);
            json_free(v);
            return NULL;
        }
        m->key = key;
        m->val = val;
        m->next = v->members;
        v->members = m;
        skip_ws(p);
        if (p->s[p->i] == ',') {
            p->i++;
            continue;
        }
        if (p->s[p->i] == '}') {
            p->i++;
            break;
        }
        json_free(v);
        return NULL;
    }
    return v;
}

static JValue *parse_value(Parser *p) {
    skip_ws(p);
    char c = p->s[p->i];
    if (c == '{') return parse_object(p);
    if (c == '[') return parse_array(p);
    if (c == '"') {
        char *s = parse_string(p);
        if (!s) return NULL;
        JValue *v = new_value(JSTR);
        if (!v) {
            free(s);
            return NULL;
        }
        v->str = s;
        return v;
    }
    if (strncmp(p->s + p->i, "true", 4) == 0) {
        p->i += 4;
        JValue *v = new_value(JBOOL);
        if (v) v->boolean = 1;
        return v;
    }
    if (strncmp(p->s + p->i, "false", 5) == 0) {
        p->i += 5;
        JValue *v = new_value(JBOOL);
        if (v) v->boolean = 0;
        return v;
    }
    if (strncmp(p->s + p->i, "null", 4) == 0) {
        p->i += 4;
        return new_value(JNULL);
    }
    {
        char *end = NULL;
        double d = strtod(p->s + p->i, &end);
        if (end == p->s + p->i) return NULL;
        p->i = (size_t)(end - p->s);
        JValue *v = new_value(JNUM);
        if (v) v->num = d;
        return v;
    }
}

JValue *json_parse(const char *text) {
    Parser p;
    p.s = text;
    p.i = 0;
    return parse_value(&p);
}

void json_free(JValue *v) {
    if (!v) return;
    free(v->str);
    if (v->items) {
        int i;
        for (i = 0; i < v->count; i++) json_free(v->items[i]);
        free(v->items);
    }
    {
        JMember *m = v->members;
        while (m) {
            JMember *n = m->next;
            free(m->key);
            json_free(m->val);
            free(m);
            m = n;
        }
    }
    free(v);
}

JValue *json_get(JValue *obj, const char *key) {
    JMember *m;
    if (!obj || obj->type != JOBJ) return NULL;
    for (m = obj->members; m; m = m->next)
        if (strcmp(m->key, key) == 0) return m->val;
    return NULL;
}

const char *json_get_str(JValue *obj, const char *key, const char *def) {
    JValue *v = json_get(obj, key);
    if (v && v->type == JSTR && v->str) return v->str;
    return def;
}

double json_get_num(JValue *obj, const char *key, double def) {
    JValue *v = json_get(obj, key);
    if (v && v->type == JNUM) return v->num;
    return def;
}

int json_get_bool(JValue *obj, const char *key, int def) {
    JValue *v = json_get(obj, key);
    if (v && v->type == JBOOL) return v->boolean;
    return def;
}

const char *json_str(JValue *v, const char *def) {
    if (v && v->type == JSTR && v->str) return v->str;
    return def;
}

double json_num(JValue *v, double def) {
    if (v && v->type == JNUM) return v->num;
    return def;
}

int json_bool(JValue *v, int def) {
    if (v && v->type == JBOOL) return v->boolean;
    return def;
}

int json_arr_len(JValue *arr) {
    if (arr && arr->type == JARR) return arr->count;
    return 0;
}

JValue *json_arr_at(JValue *arr, int i) {
    if (!arr || arr->type != JARR || i < 0 || i >= arr->count) return NULL;
    return arr->items[i];
}
