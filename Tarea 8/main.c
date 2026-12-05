#include "model.h"
#include "storage.h"
#include "tui.h"

#include <conio.h>
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

static char g_data_path[512];
static int cur_row = 4;
static const char *g_title = "";

static void init_paths(void) {
    char exe[MAX_PATH];
    DWORD n = GetModuleFileNameA(NULL, exe, MAX_PATH);
    char *slash;
    if (n == 0) {
        snprintf(g_data_path, sizeof(g_data_path), "prestamos.json");
        return;
    }
    slash = strrchr(exe, '\\');
    if (!slash) slash = strrchr(exe, '/');
    if (slash) *(slash + 1) = '\0';
    else exe[0] = '\0';
    snprintf(g_data_path, sizeof(g_data_path), "%sprestamos.json", exe);
}

static void today_str(char *buf, size_t cap) {
    time_t t = time(NULL);
    struct tm *tmv = localtime(&t);
    if (tmv) strftime(buf, cap, "%Y-%m-%d", tmv);
    else snprintf(buf, cap, "1970-01-01");
}

static void screen_start(const char *title) {
    g_title = title;
    tui_fill_screen("234");
    tui_draw_header(title);
    cur_row = 4;
}

static void paginate(void) {
    tui_set_color("245", "234");
    tui_move(1, tui_height());
    printf("  -- Presione una tecla para continuar --");
    tui_reset_color();
    fflush(stdout);
    _getch();
    screen_start(g_title);
}

static void out_line(const char *fmt, ...) {
    va_list ap;
    if (cur_row >= tui_height() - 1) paginate();
    tui_set_color("252", "234");
    tui_move(1, cur_row);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    tui_reset_color();
    cur_row++;
}

static void out_color(const char *fg, const char *fmt, ...) {
    va_list ap;
    if (cur_row >= tui_height() - 1) paginate();
    tui_set_color(fg, "234");
    tui_move(1, cur_row);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    tui_reset_color();
    cur_row++;
}

static void trim_ws(char *s) {
    char *start = s;
    char *end;
    while (*start && isspace((unsigned char)*start)) start++;
    if (start != s) memmove(s, start, strlen(start) + 1);
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) *--end = '\0';
}

static int read_field(const char *label, char *out, int cap) {
    int col;
    tui_set_color("245", "234");
    tui_move(1, cur_row);
    printf("%s", label);
    tui_reset_color();
    col = tui_utf8_cols(label) + 1;
    if (!tui_read_line(col, cur_row, cap, out)) {
        cur_row++;
        return 0;
    }
    trim_ws(out);
    cur_row++;
    return 1;
}

static int read_int_field(const char *label, int *out) {
    char buf[64];
    for (;;) {
        char *end;
        long v;
        if (!read_field(label, buf, sizeof(buf))) return 0;
        if (buf[0] == '\0') {
            *out = 0;
            return 1;
        }
        end = NULL;
        v = strtol(buf, &end, 10);
        if (end && *end == '\0' && end != buf) {
            *out = (int)v;
            return 1;
        }
        out_color("203", "  Valor invalido. Intente de nuevo.");
    }
}

static int read_double_field(const char *label, double *out) {
    char buf[64];
    for (;;) {
        char *end;
        char *q;
        double v;
        if (!read_field(label, buf, sizeof(buf))) return 0;
        if (buf[0] == '\0') {
            *out = 0;
            return 1;
        }
        for (q = buf; *q; q++)
            if (*q == ',') *q = '.';
        end = NULL;
        v = strtod(buf, &end);
        if (end && *end == '\0' && end != buf) {
            *out = v;
            return 1;
        }
        out_color("203", "  Valor invalido. Intente de nuevo.");
    }
}

static int confirm_prompt(const char *msg) {
    tui_set_color("221", "234");
    tui_move(1, cur_row);
    printf("%s [S/N]: ", msg);
    tui_reset_color();
    fflush(stdout);
    cur_row++;
    for (;;) {
        int c = _getch();
        if (c == 's' || c == 'S' || c == 'y' || c == 'Y') return 1;
        if (c == 'n' || c == 'N' || c == 27) return 0;
    }
}

static void guardar(void) {
    storage_save(g_data_path);
}

static int contains_ci(const char *hay, const char *needle) {
    size_t nl;
    const char *p;
    if (!needle[0]) return 1;
    nl = strlen(needle);
    for (p = hay; *p; p++) {
        size_t i = 0;
        while (i < nl && p[i] &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
            i++;
        if (i == nl) return 1;
    }
    return 0;
}

static int is_all_digits(const char *s) {
    if (!*s) return 0;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

static int is_valid_date(const char *s) {
    static const int dias_mes[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int i, y, m, d, maxd;
    if (strlen(s) != 10) return 0;
    for (i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            if (s[i] != '-') return 0;
        } else if (!isdigit((unsigned char)s[i])) {
            return 0;
        }
    }
    y = (s[0] - '0') * 1000 + (s[1] - '0') * 100 + (s[2] - '0') * 10 + (s[3] - '0');
    m = (s[5] - '0') * 10 + (s[6] - '0');
    d = (s[8] - '0') * 10 + (s[9] - '0');
    if (y < 1900 || y > 2100 || m < 1 || m > 12 || d < 1) return 0;
    maxd = dias_mes[m - 1];
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) maxd = 29;
    return d <= maxd;
}

static int validar_fecha(const char *fecha) {
    if (fecha[0] == '\0') return 1;
    if (is_valid_date(fecha)) return 1;
    out_color("203", "  Fecha invalida. Use el formato YYYY-MM-DD.");
    return 0;
}

static int vehicle_matches(const Vehiculo *v, const char *q) {
    char anio[16];
    if (!q[0]) return 1;
    if (is_all_digits(q)) return v->id == atoi(q);
    snprintf(anio, sizeof(anio), "%d", v->anio);
    return contains_ci(v->marca, q) || contains_ci(v->modelo, q) || contains_ci(anio, q);
}

static void print_vehiculo_row(const Vehiculo *v) {
    out_line("%-4d %-16.16s %-16.16s %-6d %12.2f", v->id, v->marca, v->modelo, v->anio,
             v->precio);
}

static void accion_agregar_vehiculo(void) {
    char marca[40], modelo[40];
    int anio;
    double precio;
    Vehiculo *v;

    screen_start("Nuevo vehiculo");
    if (!read_field("Marca: ", marca, sizeof(marca))) return;
    if (!read_field("Modelo: ", modelo, sizeof(modelo))) return;
    if (!read_int_field("Anio: ", &anio)) return;
    if (!read_double_field("Precio: ", &precio)) return;
    if (marca[0] == '\0' || modelo[0] == '\0') {
        out_color("203", "  Marca y modelo son obligatorios.");
        tui_pause();
        return;
    }
    if (anio < 1900 || anio > 2100) {
        out_color("203", "  El anio debe estar entre 1900 y 2100.");
        tui_pause();
        return;
    }
    if (precio < 0) {
        out_color("203", "  El precio no puede ser negativo.");
        tui_pause();
        return;
    }
    v = vehiculo_add(marca, modelo, anio, precio);
    guardar();
    out_line("");
    out_color("114", "  Vehiculo agregado con ID %d", v ? v->id : 0);
    tui_pause();
}

static void accion_listar_vehiculos(void) {
    Vehiculo *v;
    int n = 0;
    screen_start("Listar vehiculos");
    out_color("153", "%-4s %-16s %-16s %-6s %12s", "ID", "MARCA", "MODELO", "ANIO", "PRECIO");
    out_color("240", "------------------------------------------------------------------");
    for (v = g_vehiculos; v; v = v->sig) {
        print_vehiculo_row(v);
        n++;
    }
    if (n == 0) out_color("245", "  (no hay vehiculos registrados)");
    out_line("");
    out_line("Total: %d vehiculo(s)", n);
    tui_pause();
}

static void accion_buscar_vehiculo(void) {
    char q[64];
    Vehiculo *v;
    int found = 0;
    screen_start("Buscar vehiculo");
    out_line("Filtro por ID, marca, modelo o anio. Vacio = todos.");
    out_line("");
    if (!read_field("Busqueda: ", q, sizeof(q))) return;
    out_line("");
    out_color("153", "%-4s %-16s %-16s %-6s %12s", "ID", "MARCA", "MODELO", "ANIO", "PRECIO");
    out_color("240", "------------------------------------------------------------------");
    for (v = g_vehiculos; v; v = v->sig) {
        if (vehicle_matches(v, q)) {
            print_vehiculo_row(v);
            found++;
        }
    }
    if (!found) out_color("203", "  Sin coincidencias.");
    out_line("");
    out_line("Coincidencias: %d", found);
    tui_pause();
}

static void accion_borrar_vehiculo(void) {
    int id;
    Vehiculo *v;
    screen_start("Borrar vehiculo");
    if (!read_int_field("ID del vehiculo: ", &id)) return;
    v = vehiculo_find(id);
    if (!v) {
        out_color("203", "  No existe un vehiculo con ese ID.");
        tui_pause();
        return;
    }
    out_line("Vehiculo: %s %s %d", v->marca, v->modelo, v->anio);
    out_line("");
    if (!confirm_prompt("Confirma eliminar este vehiculo?")) return;
    if (vehiculo_delete(id)) {
        guardar();
        out_color("114", "  Vehiculo eliminado.");
    } else {
        out_color("203", "  No se pudo eliminar.");
    }
    tui_pause();
}

static int seleccionar_vehiculo(Vehiculo **out) {
    char q[64];
    int id;
    *out = NULL;

    if (!g_vehiculos) {
        screen_start("Seleccionar vehiculo");
        out_color("245", "  No hay vehiculos guardados; se capturara manualmente.");
        tui_pause();
        return 1;
    }

    for (;;) {
        Vehiculo *v;
        int found = 0;
        screen_start("Seleccionar vehiculo");
        out_line("Vincule un vehiculo guardado o deje vacio para capturarlo manual.");
        out_line("");
        if (!read_field("Buscar (ID/marca/modelo/anio, vacio=manual): ", q, sizeof(q))) return 0;
        if (q[0] == '\0') return 1;
        out_line("");
        out_color("153", "%-4s %-16s %-16s %-6s %12s", "ID", "MARCA", "MODELO", "ANIO",
                  "PRECIO");
        out_color("240", "------------------------------------------------------------------");
        for (v = g_vehiculos; v; v = v->sig) {
            if (!vehicle_matches(v, q)) continue;
            print_vehiculo_row(v);
            found++;
        }
        if (!found) {
            out_color("203", "  Sin coincidencias con esa busqueda.");
            tui_pause();
            continue;
        }
        out_line("");
        if (!read_int_field("ID del vehiculo (0 = buscar de nuevo): ", &id)) return 0;
        if (id == 0) continue;
        v = vehiculo_find(id);
        if (!v) {
            out_color("203", "  Ese ID no existe. Intente de nuevo.");
            tui_pause();
            continue;
        }
        *out = v;
        return 1;
    }
}

static void accion_agregar_cliente(void) {
    char nombre[64], telefono[32], email[64];
    char marca[40], modelo[40], fecha[16];
    int anio = 0, numMeses, idVehiculo = 0;
    double precio = 0, abono, tasa;
    Cliente *c;
    Vehiculo *veh = NULL;

    screen_start("Nuevo cliente");
    if (!read_field("Nombre: ", nombre, sizeof(nombre))) return;
    if (!read_field("Telefono: ", telefono, sizeof(telefono))) return;
    if (!read_field("Email: ", email, sizeof(email))) return;
    if (nombre[0] == '\0') {
        out_color("203", "  El nombre es obligatorio.");
        tui_pause();
        return;
    }

    if (!seleccionar_vehiculo(&veh)) return;
    screen_start("Nuevo cliente");
    out_color("153", "  Cliente: %s", nombre);
    if (veh) {
        idVehiculo = veh->id;
        snprintf(marca, sizeof(marca), "%s", veh->marca);
        snprintf(modelo, sizeof(modelo), "%s", veh->modelo);
        anio = veh->anio;
        precio = veh->precio;
        out_color("114", "  Vehiculo vinculado: #%d %s %s %d", veh->id, veh->marca,
                  veh->modelo, veh->anio);
        out_line("  Precio de venta: %.2f", precio);
    } else {
        out_line("  Captura manual del vehiculo:");
        if (!read_field("Marca: ", marca, sizeof(marca))) return;
        if (!read_field("Modelo: ", modelo, sizeof(modelo))) return;
        if (!read_int_field("Anio: ", &anio)) return;
        if (!read_double_field("Precio de venta: ", &precio)) return;
        if (marca[0] == '\0' || modelo[0] == '\0') {
            out_color("203", "  Marca y modelo son obligatorios.");
            tui_pause();
            return;
        }
        if (anio < 1900 || anio > 2100) {
            out_color("203", "  El anio debe estar entre 1900 y 2100.");
            tui_pause();
            return;
        }
        if (precio < 0) {
            out_color("203", "  El precio no puede ser negativo.");
            tui_pause();
            return;
        }
    }
    out_line("");
    if (!read_double_field("Abono inicial: ", &abono)) return;
    if (!read_double_field("Interes anual (%): ", &tasa)) return;
    if (!read_int_field("Numero de meses: ", &numMeses)) return;
    if (!read_field("Fecha inicio (YYYY-MM-DD, vacio=hoy): ", fecha, sizeof(fecha))) return;

    if (numMeses < 1 || numMeses > 600) {
        out_color("203", "  El numero de meses debe estar entre 1 y 600.");
        tui_pause();
        return;
    }
    if (abono < 0 || abono > precio) {
        out_color("203", "  El abono debe estar entre 0 y el precio de venta.");
        tui_pause();
        return;
    }
    if (tasa < 0) {
        out_color("203", "  El interes anual no puede ser negativo.");
        tui_pause();
        return;
    }
    if (fecha[0] == '\0') today_str(fecha, sizeof(fecha));
    if (!validar_fecha(fecha)) {
        tui_pause();
        return;
    }

    c = cliente_add(nombre, telefono, email, idVehiculo, marca, modelo, anio, precio, abono,
                    tasa, numMeses, fecha);
    guardar();
    out_line("");
    out_color("114", "  Cliente agregado con ID %d", c ? c->id : 0);
    out_line("  Capital financiado: %.2f", precio - abono);
    out_line("  Interes anual: %.2f%%", tasa);
    out_line("  Pago mensual: %.2f x %d meses", c ? c->pagoMensual : 0.0, numMeses);
    tui_pause();
}

static void accion_listar_clientes(void) {
    Cliente *c;
    int n = 0;
    screen_start("Listar clientes");
    out_color("153", "%-3s %-18s %-24s %-6s %10s", "ID", "NOMBRE", "VEHICULO", "MESES", "SALDO");
    out_color("240", "--------------------------------------------------------------------");
    for (c = g_clientes; c; c = c->sig) {
        char veh[128];
        snprintf(veh, sizeof(veh), "%s %s %d", c->marca, c->modelo, c->anio);
        out_line("%-3d %-18.18s %-24.24s %2d/%-2d %10.2f", c->id, c->nombre, veh,
                 cliente_meses_pagados(c), c->numMeses, cliente_saldo(c));
        n++;
    }
    if (n == 0) out_color("245", "  (no hay clientes registrados)");
    out_line("");
    out_line("Total: %d cliente(s)", n);
    tui_pause();
}

static void accion_buscar_cliente(void) {
    char q[64];
    Cliente *c;
    int found = 0;
    screen_start("Buscar cliente");
    if (!read_field("ID o nombre: ", q, sizeof(q))) return;
    out_line("");
    if (is_all_digits(q)) {
        c = cliente_find(atoi(q));
        if (c) {
            out_color("153", "%-3s %-18s %-24s %-6s %10s", "ID", "NOMBRE", "VEHICULO",
                      "MESES", "SALDO");
            {
                char veh[128];
                snprintf(veh, sizeof(veh), "%s %s %d", c->marca, c->modelo, c->anio);
                out_line("%-3d %-18.18s %-24.24s %2d/%-2d %10.2f", c->id, c->nombre, veh,
                         cliente_meses_pagados(c), c->numMeses, cliente_saldo(c));
            }
            found = 1;
        }
    } else {
        out_color("153", "%-3s %-18s %-24s %-6s %10s", "ID", "NOMBRE", "VEHICULO", "MESES",
                  "SALDO");
        for (c = g_clientes; c; c = c->sig) {
            char veh[128];
            if (!contains_ci(c->nombre, q)) continue;
            snprintf(veh, sizeof(veh), "%s %s %d", c->marca, c->modelo, c->anio);
            out_line("%-3d %-18.18s %-24.24s %2d/%-2d %10.2f", c->id, c->nombre, veh,
                     cliente_meses_pagados(c), c->numMeses, cliente_saldo(c));
            found++;
        }
    }
    if (!found) out_color("203", "  Sin coincidencias.");
    tui_pause();
}

static void accion_borrar_cliente(void) {
    int id;
    Cliente *c;
    screen_start("Borrar cliente");
    if (!read_int_field("ID del cliente: ", &id)) return;
    c = cliente_find(id);
    if (!c) {
        out_color("203", "  No existe un cliente con ese ID.");
        tui_pause();
        return;
    }
    out_line("Cliente : %s", c->nombre);
    out_line("Vehiculo: %s %s %d", c->marca, c->modelo, c->anio);
    out_line("");
    if (!confirm_prompt("Confirma eliminar este cliente y todos sus pagos?")) return;
    if (cliente_delete(id)) {
        guardar();
        out_color("114", "  Cliente eliminado.");
    } else {
        out_color("203", "  No se pudo eliminar.");
    }
    tui_pause();
}

static void accion_registrar_abono(void) {
    int id, tipo;
    Cliente *c;
    double monto, capital, saldo;
    char fecha[16];

    screen_start("Registrar abono");
    if (!read_int_field("ID del cliente: ", &id)) return;
    c = cliente_find(id);
    if (!c) {
        out_color("203", "  Cliente no encontrado.");
        tui_pause();
        return;
    }
    capital = cliente_capital_pendiente(c);
    saldo = cliente_saldo(c);
    out_line("Cliente: %s", c->nombre);
    out_line("Capital pendiente   : %.2f", capital);
    out_line("Saldo con intereses : %.2f", saldo);
    out_line("");
    out_line("1) Abono a capital (recalcula las cuotas pendientes)");
    out_line("2) Pago extra (solo reduce el saldo)");
    if (!read_int_field("Tipo de abono: ", &tipo)) return;
    if (tipo != 1 && tipo != 2) {
        out_color("203", "  Opcion invalida.");
        tui_pause();
        return;
    }
    out_line("");
    if (!read_double_field("Monto del abono: ", &monto)) return;
    if (!read_field("Fecha (YYYY-MM-DD, vacio=hoy): ", fecha, sizeof(fecha))) return;
    if (monto <= 0) {
        out_color("203", "  El monto debe ser mayor a 0.");
        tui_pause();
        return;
    }
    if (tipo == 1 && monto > capital + 0.005) {
        out_color("203", "  El abono a capital no puede superar %.2f.", capital);
        tui_pause();
        return;
    }
    if (tipo == 2 && monto > saldo + 0.005) {
        out_color("203", "  El pago extra no puede superar el saldo de %.2f.", saldo);
        tui_pause();
        return;
    }
    if (fecha[0] == '\0') today_str(fecha, sizeof(fecha));
    if (!validar_fecha(fecha)) {
        tui_pause();
        return;
    }
    cliente_add_abono_ex(c, monto, fecha, tipo == 1);
    if (tipo == 1) cliente_reaplicar_capital(c, monto, fecha);
    guardar();
    out_line("");
    out_color("114", "  Abono registrado. Nuevo saldo: %.2f", cliente_saldo(c));
    if (tipo == 1)
        out_line("  Nueva cuota mensual: %.2f   Meses pagados: %d/%d", c->pagoMensual,
                 cliente_meses_pagados(c), c->numMeses);
    tui_pause();
}

static void accion_gestionar_meses(void) {
    int id;
    Cliente *c;

    screen_start("Gestionar pagos mensuales");
    if (!read_int_field("ID del cliente: ", &id)) return;
    c = cliente_find(id);
    if (!c) {
        out_color("203", "  Cliente no encontrado.");
        tui_pause();
        return;
    }

    for (;;) {
        PagoMes *p;
        int op, mes;
        screen_start("Gestionar pagos mensuales");
        out_color("153", "Cliente: %s  |  %s %s %d", c->nombre, c->marca, c->modelo, c->anio);
        out_line("Interes anual: %.2f%%   Pago mensual: %.2f", c->tasaAnual, c->pagoMensual);
        out_line("Pagados: %d/%d   Saldo: %.2f", cliente_meses_pagados(c), c->numMeses,
                 cliente_saldo(c));
        out_line("");
        out_color("153", "MES  MONTO      INTERES    CAPITAL    SALDO       ESTADO     FECHA");
        out_color("240", "--------------------------------------------------------------------------");
        for (p = c->pagos; p; p = p->sig) {
            if (p->pagado)
                out_color("114", "%3d  %9.2f  %9.2f  %9.2f  %10.2f  %-9s  %s", p->numero,
                          p->monto, p->interes, p->capital, p->saldo, "PAGADO", p->fecha);
            else
                out_color("203", "%3d  %9.2f  %9.2f  %9.2f  %10.2f  %-9s  -", p->numero,
                          p->monto, p->interes, p->capital, p->saldo, "PENDIENTE");
        }
        out_line("");
        out_line("1) Marcar PAGADO    2) Marcar NO PAGADO    3) Volver");
        if (!read_int_field("Opcion: ", &op)) return;
        if (op == 3) return;
        if (op != 1 && op != 2) continue;
        if (!read_int_field("Numero de mes: ", &mes)) return;
        p = cliente_get_mes(c, mes);
        if (!p) {
            out_color("203", "  Mes inexistente.");
            tui_pause();
            continue;
        }
        if (op == 1) {
            p->pagado = 1;
            today_str(p->fecha, sizeof(p->fecha));
        } else {
            p->pagado = 0;
            p->fecha[0] = '\0';
        }
        guardar();
    }
}

static void accion_visualizar_pagos(void) {
    int id;
    Cliente *c;
    Abono *a;
    PagoMes *p;

    screen_start("Visualizar pagos");
    if (!read_int_field("ID del cliente: ", &id)) return;
    c = cliente_find(id);
    if (!c) {
        out_color("203", "  Cliente no encontrado.");
        tui_pause();
        return;
    }

    screen_start("Pagos del cliente");
    out_color("153", "Cliente : %s", c->nombre);
    out_line("Telefono: %s", c->telefono);
    out_line("Vehiculo: %s %s %d", c->marca, c->modelo, c->anio);
    out_line("Inicio  : %s", c->fechaInicio);
    out_line("Interes anual: %.2f%%", c->tasaAnual);
    out_line("");
    out_color("153", "ABONO INICIAL: %.2f", c->abonoInicial);
    out_line("");
    out_color("153", "ABONOS EXTRA");
    if (!c->abonos) out_color("245", "  (ninguno)");
    for (a = c->abonos; a; a = a->sig)
        out_line("  #%d   %.2f   %s   %s", a->id, a->monto, a->fecha,
                 a->aplicado ? "A CAPITAL" : "CREDITO");
    out_line("");
    out_color("153", "PAGOS MENSUALES");
    out_color("153", "  MES  MONTO      INTERES    CAPITAL    SALDO       ESTADO");
    for (p = c->pagos; p; p = p->sig) {
        if (p->pagado)
            out_color("114", "  %3d  %9.2f  %9.2f  %9.2f  %10.2f  PAGADO  %s", p->numero,
                      p->monto, p->interes, p->capital, p->saldo, p->fecha);
        else
            out_color("203", "  %3d  %9.2f  %9.2f  %9.2f  %10.2f  PENDIENTE", p->numero,
                      p->monto, p->interes, p->capital, p->saldo);
    }
    out_line("");
    out_line("Total a pagar     : %.2f", cliente_total_plan(c));
    out_line("Total pagado      : %.2f", cliente_total_pagado(c));
    out_line("Capital pendiente : %.2f", cliente_capital_pendiente(c));
    out_line("Saldo pendiente   : %.2f", cliente_saldo(c));
    tui_pause();
}

static void mostrar_reporte_cliente(Cliente *c) {
    int pagados = cliente_meses_pagados(c);
    out_color("153", "=== Cliente #%d: %s ===", c->id, c->nombre);
    out_line("  Vehiculo     : %s %s %d", c->marca, c->modelo, c->anio);
    out_line("  Telefono     : %s", c->telefono);
    out_line("  Email        : %s", c->email);
    out_line("  Precio venta : %.2f", c->precioVenta);
    out_line("  Abono inicial: %.2f", c->abonoInicial);
    out_line("  Interes anual: %.2f%%", c->tasaAnual);
    out_line("  Abonos extra : %.2f (%d pago(s))", cliente_total_abonos(c),
             cliente_num_abonos(c));
    out_line("  Pago mensual : %.2f x %d meses", c->pagoMensual, c->numMeses);
    out_line("  Meses        : %d pagados / %d pendientes", pagados, c->numMeses - pagados);
    out_line("  Total a pagar: %.2f", cliente_total_plan(c));
    out_line("  Total pagado : %.2f", cliente_total_pagado(c));
    out_line("  Capital pend.: %.2f", cliente_capital_pendiente(c));
    out_line("  Saldo        : %.2f", cliente_saldo(c));
    if (cliente_saldo(c) <= 0.005)
        out_color("114", "  Estado       : PAGADO TOTALMENTE");
    else
        out_color("221", "  Estado       : SALDO PENDIENTE");
    out_line("");
}

static void accion_reporte_general(void) {
    Cliente *c;
    int n = 0;
    screen_start("Reporte de estado de pago");
    for (c = g_clientes; c; c = c->sig) {
        mostrar_reporte_cliente(c);
        n++;
    }
    if (n == 0) out_color("245", "  No hay clientes registrados.");
    else out_line("Clientes en el reporte: %d", n);
    tui_pause();
}

static void accion_reporte_cliente(void) {
    int id;
    Cliente *c;
    screen_start("Reporte de un cliente");
    if (!read_int_field("ID del cliente: ", &id)) return;
    c = cliente_find(id);
    if (!c) {
        out_color("203", "  Cliente no encontrado.");
        tui_pause();
        return;
    }
    screen_start("Reporte de un cliente");
    mostrar_reporte_cliente(c);
    tui_pause();
}

static void menu_vehiculos(void) {
    const char *items[] = {"Agregar vehiculo", "Listar vehiculos", "Buscar vehiculo",
                           "Borrar vehiculo", "Volver"};
    for (;;) {
        int r = tui_menu("Vehiculos", items, 5);
        if (r < 0 || r == 4) return;
        switch (r) {
            case 0: accion_agregar_vehiculo(); break;
            case 1: accion_listar_vehiculos(); break;
            case 2: accion_buscar_vehiculo(); break;
            case 3: accion_borrar_vehiculo(); break;
            default: break;
        }
    }
}

static void menu_clientes(void) {
    const char *items[] = {"Agregar cliente", "Listar clientes", "Buscar cliente",
                           "Registrar abono", "Borrar cliente", "Volver"};
    for (;;) {
        int r = tui_menu("Clientes", items, 6);
        if (r < 0 || r == 5) return;
        switch (r) {
            case 0: accion_agregar_cliente(); break;
            case 1: accion_listar_clientes(); break;
            case 2: accion_buscar_cliente(); break;
            case 3: accion_registrar_abono(); break;
            case 4: accion_borrar_cliente(); break;
            default: break;
        }
    }
}

static void menu_pagos(void) {
    const char *items[] = {"Registrar abono", "Gestionar pagos mensuales",
                           "Visualizar pagos", "Volver"};
    for (;;) {
        int r = tui_menu("Pagos y abonos", items, 4);
        if (r < 0 || r == 3) return;
        switch (r) {
            case 0: accion_registrar_abono(); break;
            case 1: accion_gestionar_meses(); break;
            case 2: accion_visualizar_pagos(); break;
            default: break;
        }
    }
}

static void menu_reportes(void) {
    const char *items[] = {"Reporte general de estado de pago", "Reporte de un cliente",
                           "Volver"};
    for (;;) {
        int r = tui_menu("Reportes", items, 3);
        if (r < 0 || r == 2) return;
        switch (r) {
            case 0: accion_reporte_general(); break;
            case 1: accion_reporte_cliente(); break;
            default: break;
        }
    }
}

static int run_selftest(void) {
    char path[512];
    Vehiculo *v;
    Cliente *c;
    int vid;

    snprintf(path, sizeof(path), "selftest.json");
    model_init();
    v = vehiculo_add("Toyota", "Corolla", 2020, 15000);
    if (!v) {
        printf("SELFTEST FAIL: no se pudo crear vehiculo\n");
        return 1;
    }
    vid = v->id;
    c = cliente_add("Juan Perez", "555-1234", "juan@mail.com", vid, "Toyota", "Corolla",
                    2020, 15000, 3000, 0, 12, "2026-01-01");
    if (!c) {
        printf("SELFTEST FAIL: no se pudo crear cliente\n");
        return 1;
    }
    cliente_add_abono(c, 500, "2026-02-01");
    {
        PagoMes *m = cliente_get_mes(c, 1);
        if (m) {
            m->pagado = 1;
            snprintf(m->fecha, sizeof(m->fecha), "2026-02-01");
        }
    }
    {
        Cliente *ci = cliente_add("Cliente Interes", "", "", 0, "Honda", "Civic", 2024,
                                  1000000, 200000, 18, 36, "2026-01-01");
        if (!ci) {
            printf("SELFTEST FAIL: no se pudo crear cliente con interes\n");
            return 1;
        }
        if (fabs(ci->pagoMensual - 28921.92) > 0.01) {
            printf("SELFTEST FAIL: cuota con interes %.2f\n", ci->pagoMensual);
            return 1;
        }
        if (!ci->pagos || fabs(ci->pagos->interes - 12000.00) > 0.01 ||
            fabs(ci->pagos->capital - 16921.92) > 0.01 ||
            fabs(ci->pagos->saldo - 783078.08) > 0.01) {
            printf("SELFTEST FAIL: desglose del primer mes\n");
            return 1;
        }
    }
    {
        Cliente *ca = cliente_add("Abono Capital", "", "", 0, "Test", "Capital", 2026,
                                  12000, 0, 0, 12, "2026-01-01");
        if (!ca) {
            printf("SELFTEST FAIL: no se pudo crear cliente para abono a capital\n");
            return 1;
        }
        cliente_add_abono_ex(ca, 2000, "2026-02-01", 1);
        cliente_reaplicar_capital(ca, 2000, "2026-02-01");
        if (fabs(ca->pagoMensual - (10000.0 / 12.0)) > 0.01) {
            printf("SELFTEST FAIL: cuota reamortizada %.2f\n", ca->pagoMensual);
            return 1;
        }
        if (fabs(cliente_saldo(ca) - 10000.0) > 0.01 ||
            fabs(cliente_capital_pendiente(ca) - 10000.0) > 0.01) {
            printf("SELFTEST FAIL: saldo tras abono a capital %.2f\n", cliente_saldo(ca));
            return 1;
        }
        if (fabs(cliente_total_pagado(ca) - 2000.0) > 0.01 ||
            fabs(cliente_total_plan(ca) - 12000.0) > 0.01) {
            printf("SELFTEST FAIL: totales tras abono a capital\n");
            return 1;
        }
        if (!ca->abonos || ca->abonos->aplicado != 1) {
            printf("SELFTEST FAIL: abono a capital no marcado como aplicado\n");
            return 1;
        }
    }
    if (!storage_save(path)) {
        printf("SELFTEST FAIL: guardar\n");
        return 1;
    }
    model_free_all();
    if (!storage_load(path)) {
        printf("SELFTEST FAIL: cargar\n");
        return 1;
    }
    if (!g_vehiculos || g_vehiculos->id != vid) {
        printf("SELFTEST FAIL: vehiculo recargado\n");
        return 1;
    }
    c = g_clientes;
    if (!c || strcmp(c->nombre, "Juan Perez") != 0) {
        printf("SELFTEST FAIL: cliente recargado\n");
        return 1;
    }
    if (c->numMeses != 12) {
        printf("SELFTEST FAIL: numMeses=%d\n", c->numMeses);
        return 1;
    }
    if (cliente_meses_pagados(c) != 1) {
        printf("SELFTEST FAIL: meses pagados=%d\n", cliente_meses_pagados(c));
        return 1;
    }
    if (!c->abonos || c->abonos->monto != 500) {
        printf("SELFTEST FAIL: abono recargado\n");
        return 1;
    }
    {
        double mensual = (15000 - 3000) / 12.0;
        double esperado = 3000 + 500 + mensual;
        double tp = cliente_total_pagado(c);
        if (tp < esperado - 0.01 || tp > esperado + 0.01) {
            printf("SELFTEST FAIL: total pagado %.2f vs %.2f\n", tp, esperado);
            return 1;
        }
    }
    {
        Cliente *ci;
        for (ci = g_clientes; ci; ci = ci->sig)
            if (strcmp(ci->nombre, "Cliente Interes") == 0) break;
        if (!ci) {
            printf("SELFTEST FAIL: cliente con interes no recargado\n");
            return 1;
        }
        if (fabs(ci->tasaAnual - 18.0) > 0.01) {
            printf("SELFTEST FAIL: tasa anual recargada %.2f\n", ci->tasaAnual);
            return 1;
        }
        if (!ci->pagos || fabs(ci->pagos->interes - 12000.00) > 0.01 ||
            fabs(ci->pagos->capital - 16921.92) > 0.01 ||
            fabs(ci->pagos->saldo - 783078.08) > 0.01) {
            printf("SELFTEST FAIL: desglose del primer mes recargado\n");
            return 1;
        }
    }
    {
        Cliente *ca;
        for (ca = g_clientes; ca; ca = ca->sig)
            if (strcmp(ca->nombre, "Abono Capital") == 0) break;
        if (!ca) {
            printf("SELFTEST FAIL: cliente con abono a capital no recargado\n");
            return 1;
        }
        if (!ca->abonos || ca->abonos->aplicado != 1) {
            printf("SELFTEST FAIL: campo aplicado no recargado\n");
            return 1;
        }
        if (fabs(ca->pagoMensual - (10000.0 / 12.0)) > 0.01 ||
            fabs(cliente_saldo(ca) - 10000.0) > 0.10) {
            printf("SELFTEST FAIL: plan reamortizado no recargado\n");
            return 1;
        }
    }
    model_free_all();
    remove(path);
    printf("SELFTEST OK\n");
    return 0;
}

int main(int argc, char **argv) {
    init_paths();

    if (argc > 1 && strcmp(argv[1], "selftest") == 0) return run_selftest();

    model_init();
    storage_load(g_data_path);

    tui_init();
    for (;;) {
        const char *items[] = {"Vehiculos", "Clientes", "Pagos / Abonos", "Reportes",
                               "Guardar datos", "Salir"};
        int r = tui_menu("Menu principal", items, 6);
        if (r < 0 || r == 5) break;
        switch (r) {
            case 0: menu_vehiculos(); break;
            case 1: menu_clientes(); break;
            case 2: menu_pagos(); break;
            case 3: menu_reportes(); break;
            case 4:
                if (storage_save(g_data_path)) {
                    screen_start("Guardar datos");
                    out_color("114", "  Datos guardados en:");
                    out_line("  %s", g_data_path);
                    tui_pause();
                } else {
                    screen_start("Guardar datos");
                    out_color("203", "  Error al guardar los datos.");
                    tui_pause();
                }
                break;
            default: break;
        }
    }

    storage_save(g_data_path);
    model_free_all();
    tui_shutdown();
    return 0;
}
