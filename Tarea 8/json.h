#ifndef JSON_H
#define JSON_H

#include <stddef.h>

typedef enum { JNULL, JBOOL, JNUM, JSTR, JARR, JOBJ } JType;

typedef struct JValue JValue;

typedef struct JMember {
    char *key;
    JValue *val;
    struct JMember *next;
} JMember;

struct JValue {
    JType type;
    int boolean;
    double num;
    char *str;
    JValue **items;
    int count;
    JMember *members;
};

JValue *json_parse(const char *text);
void json_free(JValue *v);

JValue *json_get(JValue *obj, const char *key);
const char *json_get_str(JValue *obj, const char *key, const char *def);
double json_get_num(JValue *obj, const char *key, double def);
int json_get_bool(JValue *obj, const char *key, int def);

const char *json_str(JValue *v, const char *def);
double json_num(JValue *v, double def);
int json_bool(JValue *v, int def);

int json_arr_len(JValue *arr);
JValue *json_arr_at(JValue *arr, int i);

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} StrBuf;

void sb_init(StrBuf *sb);
void sb_free(StrBuf *sb);
void sb_append(StrBuf *sb, const char *s);
void sb_appendf(StrBuf *sb, const char *fmt, ...);
void sb_append_json_string(StrBuf *sb, const char *s);

#endif
