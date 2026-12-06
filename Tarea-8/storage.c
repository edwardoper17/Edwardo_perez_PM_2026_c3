#include "storage.h"
#include "json.h"
#include "model.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void save_vehiculos(StrBuf *sb) {
    Vehiculo *v;
    int first = 1;
    sb_append(sb, "\n  \"vehiculos\": [");
    for (v = g_vehiculos; v; v = v->sig) {
        if (!first) sb_append(sb, ",");
        first = 0;
        sb_append(sb, "\n    {\"id\":");
        sb_appendf(sb, "%d", v->id);
        sb_append(sb, ",\"marca\":");
        sb_append_json_string(sb, v->marca);
        sb_append(sb, ",\"modelo\":");
        sb_append_json_string(sb, v->modelo);
        sb_appendf(sb, ",\"anio\":%d", v->anio);
        sb_appendf(sb, ",\"precio\":%.2f}", v->precio);
    }
    sb_append(sb, "\n  ]");
}

static void save_clientes(StrBuf *sb) {
    Cliente *c;
    int first = 1;
    sb_append(sb, ",\n  \"clientes\": [");
    for (c = g_clientes; c; c = c->sig) {
        Abono *a;
        PagoMes *p;
        int fa = 1;
        int fp = 1;

        if (!first) sb_append(sb, ",");
        first = 0;
        sb_append(sb, "\n    {");
        sb_appendf(sb, "\"id\":%d", c->id);
        sb_append(sb, ",\"nombre\":");
        sb_append_json_string(sb, c->nombre);
        sb_append(sb, ",\"telefono\":");
        sb_append_json_string(sb, c->telefono);
        sb_append(sb, ",\"email\":");
        sb_append_json_string(sb, c->email);
        sb_appendf(sb, ",\"idVehiculo\":%d", c->idVehiculo);
        sb_append(sb, ",\"marca\":");
        sb_append_json_string(sb, c->marca);
        sb_append(sb, ",\"modelo\":");
        sb_append_json_string(sb, c->modelo);
        sb_appendf(sb, ",\"anio\":%d", c->anio);
        sb_appendf(sb, ",\"precioVenta\":%.2f", c->precioVenta);
        sb_appendf(sb, ",\"abonoInicial\":%.2f", c->abonoInicial);
        sb_appendf(sb, ",\"tasaAnual\":%.2f", c->tasaAnual);
        sb_appendf(sb, ",\"numMeses\":%d", c->numMeses);
        sb_appendf(sb, ",\"pagoMensual\":%.2f", c->pagoMensual);
        sb_append(sb, ",\"fechaInicio\":");
        sb_append_json_string(sb, c->fechaInicio);

        sb_append(sb, ",\"abonos\":[");
        for (a = c->abonos; a; a = a->sig) {
            if (!fa) sb_append(sb, ",");
            fa = 0;
            sb_append(sb, "\n      {");
            sb_appendf(sb, "\"id\":%d", a->id);
            sb_appendf(sb, ",\"monto\":%.2f", a->monto);
            sb_append(sb, ",\"fecha\":");
            sb_append_json_string(sb, a->fecha);
            sb_appendf(sb, ",\"aplicado\":%d", a->aplicado ? 1 : 0);
            sb_append(sb, "}");
        }
        sb_append(sb, "\n    ],\"pagos\":[");
        for (p = c->pagos; p; p = p->sig) {
            if (!fp) sb_append(sb, ",");
            fp = 0;
            sb_append(sb, "\n      {");
            sb_appendf(sb, "\"numero\":%d", p->numero);
            sb_appendf(sb, ",\"monto\":%.2f", p->monto);
            sb_appendf(sb, ",\"interes\":%.2f", p->interes);
            sb_appendf(sb, ",\"capital\":%.2f", p->capital);
            sb_appendf(sb, ",\"saldo\":%.2f", p->saldo);
            sb_appendf(sb, ",\"pagado\":%d", p->pagado);
            sb_append(sb, ",\"fecha\":");
            sb_append_json_string(sb, p->fecha);
            sb_append(sb, "}");
        }
        sb_append(sb, "\n    ]}");
    }
    sb_append(sb, "\n  ]");
}

int storage_save(const char *path) {
    StrBuf sb;
    FILE *f;
    char tmp[600];
    int ok;

    sb_init(&sb);
    sb_append(&sb, "{");
    save_vehiculos(&sb);
    save_clientes(&sb);
    sb_append(&sb, "\n}\n");

    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f) {
        sb_free(&sb);
        return 0;
    }
    ok = fwrite(sb.data ? sb.data : "", 1, sb.len, f) == sb.len;
    if (fclose(f) != 0) ok = 0;
    if (ok) {
        remove(path);
        if (rename(tmp, path) != 0) ok = 0;
    }
    if (!ok) remove(tmp);
    sb_free(&sb);
    return ok;
}

static void load_vehiculos(JValue *arr) {
    int i;
    int n = json_arr_len(arr);
    for (i = 0; i < n; i++) {
        JValue *o = json_arr_at(arr, i);
        Vehiculo *v = (Vehiculo *)calloc(1, sizeof(Vehiculo));
        if (!v) return;
        v->id = (int)json_get_num(o, "id", 0);
        snprintf(v->marca, sizeof(v->marca), "%s", json_get_str(o, "marca", ""));
        snprintf(v->modelo, sizeof(v->modelo), "%s", json_get_str(o, "modelo", ""));
        v->anio = (int)json_get_num(o, "anio", 0);
        v->precio = json_get_num(o, "precio", 0);
        model_append_vehiculo(v);
    }
}

static void load_clientes(JValue *arr) {
    int i;
    int n = json_arr_len(arr);
    for (i = 0; i < n; i++) {
        JValue *o = json_arr_at(arr, i);
        JValue *abs;
        JValue *pgs;
        int k;
        Cliente *c = (Cliente *)calloc(1, sizeof(Cliente));
        Abono *atail = NULL;
        PagoMes *ptail = NULL;
        if (!c) return;

        c->id = (int)json_get_num(o, "id", 0);
        snprintf(c->nombre, sizeof(c->nombre), "%s", json_get_str(o, "nombre", ""));
        snprintf(c->telefono, sizeof(c->telefono), "%s", json_get_str(o, "telefono", ""));
        snprintf(c->email, sizeof(c->email), "%s", json_get_str(o, "email", ""));
        c->idVehiculo = (int)json_get_num(o, "idVehiculo", 0);
        snprintf(c->marca, sizeof(c->marca), "%s", json_get_str(o, "marca", ""));
        snprintf(c->modelo, sizeof(c->modelo), "%s", json_get_str(o, "modelo", ""));
        c->anio = (int)json_get_num(o, "anio", 0);
        c->precioVenta = json_get_num(o, "precioVenta", 0);
        c->abonoInicial = json_get_num(o, "abonoInicial", 0);
        c->tasaAnual = json_get_num(o, "tasaAnual", 0);
        c->numMeses = (int)json_get_num(o, "numMeses", 0);
        c->pagoMensual = json_get_num(o, "pagoMensual", 0);
        snprintf(c->fechaInicio, sizeof(c->fechaInicio), "%s", json_get_str(o, "fechaInicio", ""));
        c->pagos = NULL;
        c->abonos = NULL;

        abs = json_get(o, "abonos");
        for (k = 0; k < json_arr_len(abs); k++) {
            JValue *ao = json_arr_at(abs, k);
            Abono *a = (Abono *)calloc(1, sizeof(Abono));
            if (!a) break;
            a->id = (int)json_get_num(ao, "id", 0);
            a->monto = json_get_num(ao, "monto", 0);
            snprintf(a->fecha, sizeof(a->fecha), "%s", json_get_str(ao, "fecha", ""));
            a->aplicado = (int)json_get_num(ao, "aplicado", 0);
            a->sig = NULL;
            if (!c->abonos) c->abonos = a;
            else atail->sig = a;
            atail = a;
        }

        pgs = json_get(o, "pagos");
        for (k = 0; k < json_arr_len(pgs); k++) {
            JValue *po = json_arr_at(pgs, k);
            PagoMes *p = (PagoMes *)calloc(1, sizeof(PagoMes));
            if (!p) break;
            p->numero = (int)json_get_num(po, "numero", 0);
            p->monto = json_get_num(po, "monto", 0);
            p->interes = json_get_num(po, "interes", 0);
            p->capital = json_get_num(po, "capital", 0);
            p->saldo = json_get_num(po, "saldo", 0);
            p->pagado = json_get_bool(po, "pagado", (int)json_get_num(po, "pagado", 0));
            snprintf(p->fecha, sizeof(p->fecha), "%s", json_get_str(po, "fecha", ""));
            p->sig = NULL;
            if (!c->pagos) c->pagos = p;
            else ptail->sig = p;
            ptail = p;
        }

        model_append_cliente(c);
    }
}

int storage_load(const char *path) {
    FILE *f;
    long n;
    char *buf;
    size_t rd;
    JValue *root;

    f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return 0;
    }
    n = ftell(f);
    if (n <= 0) {
        fclose(f);
        return 0;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return 0;
    }
    buf = (char *)malloc((size_t)n + 1);
    if (!buf) {
        fclose(f);
        return 0;
    }
    rd = fread(buf, 1, (size_t)n, f);
    buf[rd] = '\0';
    fclose(f);

    root = json_parse(buf);
    free(buf);
    if (!root) return 0;

    model_free_all();
    load_vehiculos(json_get(root, "vehiculos"));
    load_clientes(json_get(root, "clientes"));
    json_free(root);
    return 1;
}
