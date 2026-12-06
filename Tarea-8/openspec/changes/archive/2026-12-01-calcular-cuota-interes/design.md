# Design

## Context

Ver `proposal.md - Why`. El programa es una TUI en C11 con modelo en listas enlazadas (`model.c`), persistencia JSON manual (`storage.c`, `json.c`) y pantallas en `main.c`. Hoy `Cliente` no tiene tasa de interés y `generar_meses` reparte `precioVenta - abonoInicial` en cuotas iguales (`model.c:201`). Los montos se muestran con `%.2f` y el selftest de `main.c` verifica el cálculo sin interés.

## Goals / Non-Goals

**Goals:**
- Calcular cuota fija con interés anual y generar la tabla de amortización con interés, capital y saldo por mes.
- Mantener la persistencia JSON y la retrocompatibilidad con `prestamos.json` existente.
- No cambiar el lenguaje ni las dependencias: C11, MinGW/GCC.

**Non-Goals:**
- No se recalcula la tabla ante abonos extraordinarios (los abonos solo reducen el saldo a pagar, no reamortizan).
- No se manejan tasas variables ni cambios de tasa durante la vida del préstamo.
- No se cambia el sistema de amortización (se mantiene cuota fija francesa).

## Decisions

- **Fórmula de cuota fija (amortización francesa).** `i = tasaAnual / 100 / 12`; si `i == 0`, `C = P / n`; si no, `C = P * i / (1 - pow(1 + i, -n))`, con `P = max(precioVenta - abonoInicial, 0)`. Alternativa simple-interest (interés sobre monto total) se descarta porque sobreestima y no es el estándar que pidió el usuario.
- **Campos nuevos en `Cliente`.** Se agrega `double tasaAnual;`. Se conserva el signo/escala en porcentaje anual (ej. `18.0`) en la UI y se convierte a tasa mensual solo en el cálculo.
- **Desglose por mes en `PagoMes`.** Se agregan `double interes;`, `double capital;` y `double saldo;`. Se almacenan en JSON para que la tabla se muestre y persista sin recomputar. Alternativa: recalcular al vuelo; se descarta por simplicidad de render y para preservar exactamente lo mostrado.
- **`generar_meses` calcula el plan completo.** Calcula la cuota, luego itera: `interes = saldo * i`, `capital = cuota - interes`, `saldo -= capital`. En la última cuota se ajusta `capital`/`monto` para dejar el saldo exactamente en 0 (absorbe redondeo). Si `tasaAnual == 0`, el desglose da `interes = 0` y `capital = cuota`.
- **Saldo y totales con interés.** El total a pagar pasa a ser `abonoInicial + suma(cuotas)`. El saldo pendiente se calcula como `suma(cuotas no pagadas) - suma(abonos extra)`, con piso en 0; así los abonos extra siguen reduciendo el saldo como hoy. Se ajusta `cliente_saldo` y la base de `cliente_total_pagado`/reportes en consecuencia.
- **Retrocompatibilidad en carga.** `storage_load` lee `tasaAnual` con valor por defecto 0; `interes`/`capital`/`saldo` por mes con valor por defecto 0 si faltan. Registros viejos se comportan como préstamo sin interés.

## Risks / Trade-offs

- **`pow` requiere `math.h` y posiblemente `-lm`.** → En MinGW/GCC normalmente enlaza con la libc; si falla el enlace, agregar `-lm` a `build.ps1` y `compilar.bat`.
- **Redondeo de centavos acumulado en la última cuota.** → Ajustar el último mes para que el saldo final sea 0.
- **`storage.json` cambia de formato (campos nuevos).** → Carga tolerante a campos faltantes (default 0); no se rompe la lectura de archivos anteriores.
- **El selftest actual asume cálculo sin interés.** → Pasar tasa 0 en el selftest y mantener las aserciones existentes; agregar un caso con interés si se desea.
