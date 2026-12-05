#ifndef MODEL_H
#define MODEL_H

typedef struct PagoMes {
    int numero;
    double monto;
    double interes;
    double capital;
    double saldo;
    int pagado;
    char fecha[16];
    struct PagoMes *sig;
} PagoMes;

typedef struct Abono {
    int id;
    double monto;
    char fecha[16];
    int aplicado;
    struct Abono *sig;
} Abono;

typedef struct Vehiculo {
    int id;
    char marca[40];
    char modelo[40];
    int anio;
    double precio;
    struct Vehiculo *sig;
} Vehiculo;

typedef struct Cliente {
    int id;
    char nombre[64];
    char telefono[32];
    char email[64];
    int idVehiculo;
    char marca[40];
    char modelo[40];
    int anio;
    double precioVenta;
    double abonoInicial;
    double tasaAnual;
    int numMeses;
    double pagoMensual;
    char fechaInicio[16];
    PagoMes *pagos;
    Abono *abonos;
    struct Cliente *sig;
} Cliente;

extern Vehiculo *g_vehiculos;
extern Cliente *g_clientes;

void model_init(void);
void model_free_all(void);

void model_append_vehiculo(Vehiculo *v);
void model_append_cliente(Cliente *c);

int next_vehiculo_id(void);
int next_cliente_id(void);
int next_abono_id(Cliente *c);

Vehiculo *vehiculo_add(const char *marca, const char *modelo, int anio, double precio);
Vehiculo *vehiculo_find(int id);
int vehiculo_delete(int id);

Cliente *cliente_add(const char *nombre, const char *telefono, const char *email,
                     int idVehiculo, const char *marca, const char *modelo, int anio,
                     double precioVenta, double abonoInicial, double tasaAnual,
                     int numMeses, const char *fechaInicio);
Cliente *cliente_find(int id);
int cliente_delete(int id);

void generar_meses(Cliente *c);
Abono *cliente_add_abono(Cliente *c, double monto, const char *fecha);
Abono *cliente_add_abono_ex(Cliente *c, double monto, const char *fecha, int aplicado);
void cliente_reaplicar_capital(Cliente *c, double monto, const char *fecha);
PagoMes *cliente_get_mes(Cliente *c, int numero);

int cliente_num_abonos(Cliente *c);
double cliente_total_abonos(Cliente *c);
double cliente_total_pagado(Cliente *c);
double cliente_total_plan(Cliente *c);
int cliente_meses_pagados(Cliente *c);
double cliente_saldo(Cliente *c);
double cliente_capital_pendiente(Cliente *c);

#endif
