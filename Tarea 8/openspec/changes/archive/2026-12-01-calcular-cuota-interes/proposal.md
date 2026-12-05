# Proposal

## Why

El programa actual de préstamos de vehículos calcula la cuota mensual dividiendo el saldo financiado entre los meses, sin aplicar ningún interés (`main.c:297`, `model.c:201`). Esto subestima lo que el cliente realmente paga y no refleja un préstamo real. Se necesita cobrar un interés anual y generar una tabla de amortización correcta.

## What Changes

- Se agrega el **interés anual** como dato del préstamo (tasa porcentual anual, ej. 18%).
- La cuota mensual se calcula con **amortización francesa** (cuota fija): `C = P * i / (1 - (1 + i)^(-n))`, donde `P = precioVenta - abonoInicial`, `i = tasaAnual / 100 / 12` y `n = numMeses`. Si la tasa es 0, se conserva `P / n`.
- Cada mes de la tabla de amortización registra **interés**, **capital amortizado** y **saldo** (además del monto de cuota ya existente).
- El alta de cliente pide el interés anual y valida la tasa (>= 0).
- Los totales y el saldo pendiente consideran el interés acumulado del plan de pagos.
- Se actualiza la persistencia JSON para guardar y cargar la tasa de interés y los componentes de cada cuota.
- **Compatibilidad**: los préstamos existentes sin el campo de interés se cargan con tasa 0 (comportamiento equivalente al actual).

### Base existente (sin cambios)

Las funcionalidades ya implementadas se conservan tal cual: gestión de vehículos (marca, modelo, año), alta/búsqueda/borrado de clientes, listas enlazadas, memoria dinámica, persistencia JSON, registro de abonos, gestión de pagos mensuales, reporte de estado de pago, lista de meses y marcado de pagado/no pagado. Este cambio solo altera el cálculo de la cuota y la vista de saldo (punto 11) para reflejar el interés.

## Capabilities

### New Capabilities

- `calculo-prestamo`: cálculo de la cuota mensual con interés anual, generación de la tabla de amortización (interés, capital, saldo) y totales del préstamo.

### Modified Capabilities

<!-- Ninguna capability existente; el proyecto aún no tiene specs. -->

## Impact

- **Código**: `model.h`/`model.c` (campos `tasaAnual`, interés/capital/saldo por mes; función de cálculo), `main.c` (captura de interés anual, validaciones y visualización), `storage.c` (serialización JSON), `storage.json` de datos existentes (retrocompatible).
- **Datos**: `prestamos.json` gana campos nuevos; los registros viejos se leen con tasa 0.
- **Dependencias**: ninguna nueva; se mantiene C11 y la compilación con MinGW/GCC (`build.ps1`).
