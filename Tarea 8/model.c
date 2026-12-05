#include "model.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Vehiculo *g_vehiculos = NULL;
Cliente *g_clientes = NULL;

void model_init(void) {
    g_vehiculos = NULL;
    g_clientes = NULL;
}

void model_append_vehiculo(Vehiculo *v) {
    v->sig = NULL;
    if (!g_vehiculos) {
        g_vehiculos = v;
        return;
    }
    {
        Vehiculo *t = g_vehiculos;
        while (t->sig) t = t->sig;
        t->sig = v;
    }
}

void model_append_cliente(Cliente *c) {
    c->sig = NULL;
    if (!g_clientes) {
        g_clientes = c;
        return;
    }
    {
        Cliente *t = g_clientes;
        while (t->sig) t = t->sig;
        t->sig = c;
    }
}

static void free_pagos(PagoMes *p) {
    while (p) {
        PagoMes *n = p->sig;
        free(p);
        p = n;
    }
}

static void free_abonos(Abono *a) {
    while (a) {
        Abono *n = a->sig;
        free(a);
        a = n;
    }
}

void model_free_all(void) {
    Vehiculo *v = g_vehiculos;
    while (v) {
        Vehiculo *n = v->sig;
        free(v);
        v = n;
    }
    g_vehiculos = NULL;

    {
        Cliente *c = g_clientes;
        while (c) {
            Cliente *n = c->sig;
            free_pagos(c->pagos);
            free_abonos(c->abonos);
            free(c);
            c = n;
        }
    }
    g_clientes = NULL;
}

int next_vehiculo_id(void) {
    int m = 0;
    Vehiculo *v;
    for (v = g_vehiculos; v; v = v->sig)
        if (v->id > m) m = v->id;
    return m + 1;
}

int next_cliente_id(void) {
    int m = 0;
    Cliente *c;
    for (c = g_clientes; c; c = c->sig)
        if (c->id > m) m = c->id;
    return m + 1;
}

int next_abono_id(Cliente *c) {
    int m = 0;
    Abono *a;
    for (a = c->abonos; a; a = a->sig)
        if (a->id > m) m = a->id;
    return m + 1;
}

Vehiculo *vehiculo_add(const char *marca, const char *modelo, int anio, double precio) {
    Vehiculo *v = (Vehiculo *)calloc(1, sizeof(Vehiculo));
    if (!v) return NULL;
    v->id = next_vehiculo_id();
    snprintf(v->marca, sizeof(v->marca), "%s", marca);
    snprintf(v->modelo, sizeof(v->modelo), "%s", modelo);
    v->anio = anio;
    v->precio = precio;
    model_append_vehiculo(v);
    return v;
}

Vehiculo *vehiculo_find(int id) {
    Vehiculo *v;
    for (v = g_vehiculos; v; v = v->sig)
        if (v->id == id) return v;
    return NULL;
}

int vehiculo_delete(int id) {
    Vehiculo *prev = NULL;
    Vehiculo *v = g_vehiculos;
    while (v) {
        if (v->id == id) {
            if (prev) prev->sig = v->sig;
            else g_vehiculos = v->sig;
            free(v);
            return 1;
        }
        prev = v;
        v = v->sig;
    }
    return 0;
}

Cliente *cliente_add(const char *nombre, const char *telefono, const char *email,
                     int idVehiculo, const char *marca, const char *modelo, int anio,
                     double precioVenta, double abonoInicial, double tasaAnual,
                     int numMeses, const char *fechaInicio) {
    Cliente *c = (Cliente *)calloc(1, sizeof(Cliente));
    if (!c) return NULL;
    c->id = next_cliente_id();
    snprintf(c->nombre, sizeof(c->nombre), "%s", nombre);
    snprintf(c->telefono, sizeof(c->telefono), "%s", telefono);
    snprintf(c->email, sizeof(c->email), "%s", email);
    c->idVehiculo = idVehiculo;
    snprintf(c->marca, sizeof(c->marca), "%s", marca);
    snprintf(c->modelo, sizeof(c->modelo), "%s", modelo);
    c->anio = anio;
    c->precioVenta = precioVenta;
    c->abonoInicial = abonoInicial;
    c->tasaAnual = tasaAnual;
    c->numMeses = numMeses;
    c->pagoMensual = 0;
    snprintf(c->fechaInicio, sizeof(c->fechaInicio), "%s", fechaInicio);
    c->pagos = NULL;
    c->abonos = NULL;
    generar_meses(c);
    model_append_cliente(c);
    return c;
}

Cliente *cliente_find(int id) {
    Cliente *c;
    for (c = g_clientes; c; c = c->sig)
        if (c->id == id) return c;
    return NULL;
}

int cliente_delete(int id) {
    Cliente *prev = NULL;
    Cliente *c = g_clientes;
    while (c) {
        if (c->id == id) {
            if (prev) prev->sig = c->sig;
            else g_clientes = c->sig;
            free_pagos(c->pagos);
            free_abonos(c->abonos);
            free(c);
            return 1;
        }
        prev = c;
        c = c->sig;
    }
    return 0;
}

void generar_meses(Cliente *c) {
    PagoMes *tail = NULL;
    int i;
    double saldo;
    double mensual;
    double i_mensual;

    free_pagos(c->pagos);
    c->pagos = NULL;
    if (c->numMeses <= 0) return;

    saldo = c->precioVenta - c->abonoInicial;
    if (saldo < 0) saldo = 0;

    i_mensual = c->tasaAnual / 100.0 / 12.0;
    if (saldo <= 0) {
        mensual = 0;
    } else if (i_mensual <= 0) {
        mensual = saldo / c->numMeses;
    } else {
        mensual = saldo * i_mensual /
                  (1.0 - pow(1.0 + i_mensual, -(double)c->numMeses));
    }
    c->pagoMensual = mensual;

    for (i = 1; i <= c->numMeses; i++) {
        PagoMes *m = (PagoMes *)calloc(1, sizeof(PagoMes));
        double interes_aux;
        double capital_aux;
        double nuevo;
        if (!m) break;
        m->numero = i;
        interes_aux = saldo * i_mensual;
        capital_aux = mensual - interes_aux;
        nuevo = saldo - capital_aux;
        if (i == c->numMeses) {
            capital_aux = saldo;
            m->monto = interes_aux + capital_aux;
            nuevo = 0;
        } else {
            m->monto = mensual;
        }
        m->interes = interes_aux;
        m->capital = capital_aux;
        m->saldo = nuevo < 0 ? 0 : nuevo;
        m->pagado = 0;
        m->fecha[0] = '\0';
        if (!c->pagos) c->pagos = m;
        else tail->sig = m;
        tail = m;
        saldo = m->saldo;
    }
}

Abono *cliente_add_abono_ex(Cliente *c, double monto, const char *fecha, int aplicado) {
    Abono *a = (Abono *)calloc(1, sizeof(Abono));
    Abono *t;
    if (!a) return NULL;
    a->id = next_abono_id(c);
    a->monto = monto;
    snprintf(a->fecha, sizeof(a->fecha), "%s", fecha);
    a->aplicado = aplicado ? 1 : 0;
    a->sig = NULL;
    if (!c->abonos) {
        c->abonos = a;
        return a;
    }
    t = c->abonos;
    while (t->sig) t = t->sig;
    t->sig = a;
    return a;
}

Abono *cliente_add_abono(Cliente *c, double monto, const char *fecha) {
    return cliente_add_abono_ex(c, monto, fecha, 0);
}

void cliente_reaplicar_capital(Cliente *c, double monto, const char *fecha) {
    PagoMes *p;
    double principal = 0;
    double tasa;
    double mensual;
    double saldo;
    double nuevo;
    int remaining = 0;
    int idx;

    if (!c || monto <= 0) return;
    for (p = c->pagos; p; p = p->sig) {
        if (!p->pagado) {
            principal += p->capital;
            remaining++;
        }
    }
    if (remaining <= 0 || principal <= 0) return;

    nuevo = principal - monto;
    if (nuevo < 0.005) nuevo = 0;
    tasa = c->tasaAnual / 100.0 / 12.0;
    if (nuevo <= 0) mensual = 0;
    else if (tasa <= 0) mensual = nuevo / remaining;
    else mensual = nuevo * tasa / (1.0 - pow(1.0 + tasa, -(double)remaining));

    saldo = nuevo;
    idx = 0;
    for (p = c->pagos; p; p = p->sig) {
        double interes;
        double capital;
        double restante;
        if (p->pagado) continue;
        idx++;
        if (nuevo <= 0) {
            p->interes = 0;
            p->capital = 0;
            p->monto = 0;
            p->saldo = 0;
            p->pagado = 1;
            snprintf(p->fecha, sizeof(p->fecha), "%s", fecha ? fecha : "");
            continue;
        }
        interes = saldo * tasa;
        capital = mensual - interes;
        if (idx == remaining) {
            capital = saldo;
            p->monto = interes + capital;
            restante = 0;
        } else {
            p->monto = mensual;
            restante = saldo - capital;
        }
        p->interes = interes;
        p->capital = capital;
        p->saldo = restante < 0 ? 0 : restante;
        saldo = p->saldo;
    }
    c->pagoMensual = nuevo <= 0 ? 0 : mensual;
}

PagoMes *cliente_get_mes(Cliente *c, int numero) {
    PagoMes *p;
    for (p = c->pagos; p; p = p->sig)
        if (p->numero == numero) return p;
    return NULL;
}

int cliente_num_abonos(Cliente *c) {
    int n = 0;
    Abono *a;
    for (a = c->abonos; a; a = a->sig) n++;
    return n;
}

double cliente_total_abonos(Cliente *c) {
    double s = 0;
    Abono *a;
    for (a = c->abonos; a; a = a->sig) s += a->monto;
    return s;
}

double cliente_total_pagado(Cliente *c) {
    double s = c->abonoInicial;
    Abono *a;
    PagoMes *p;
    for (a = c->abonos; a; a = a->sig) s += a->monto;
    for (p = c->pagos; p; p = p->sig)
        if (p->pagado) s += p->monto;
    return s;
}

static double suma_cuotas_pendientes(Cliente *c) {
    double s = 0;
    PagoMes *p;
    for (p = c->pagos; p; p = p->sig)
        if (!p->pagado) s += p->monto;
    return s;
}

static double suma_abonos_credito(Cliente *c) {
    double s = 0;
    Abono *a;
    for (a = c->abonos; a; a = a->sig)
        if (!a->aplicado) s += a->monto;
    return s;
}

double cliente_total_plan(Cliente *c) {
    return cliente_total_pagado(c) + cliente_saldo(c);
}

int cliente_meses_pagados(Cliente *c) {
    int n = 0;
    PagoMes *p;
    for (p = c->pagos; p; p = p->sig)
        if (p->pagado) n++;
    return n;
}

double cliente_capital_pendiente(Cliente *c) {
    double s = 0;
    PagoMes *p;
    for (p = c->pagos; p; p = p->sig)
        if (!p->pagado) s += p->capital;
    return s < 0 ? 0 : s;
}

double cliente_saldo(Cliente *c) {
    double s = suma_cuotas_pendientes(c) - suma_abonos_credito(c);
    return s < 0 ? 0 : s;
}
