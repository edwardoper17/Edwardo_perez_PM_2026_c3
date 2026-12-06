# Tasks

## 1. Modelo y cálculo

- [x] 1.1 Agregar `double tasaAnual;` a `Cliente` y `double interes;`, `double capital;`, `double saldo;` a `PagoMes` en `model.h`; verificar que compila con `gcc -std=c11 -Wall -Wextra -c model.c`.
- [x] 1.2 Extender `cliente_add` para recibir la tasa anual y guardarla; actualizar las llamadas en `main.c` (alta de cliente y selftest); verificar que compila.
- [x] 1.3 Implementar el cálculo de cuota fija amortización francesa (con caso `tasa == 0`) y generar en `generar_meses` el desglose interés/capital/saldo por mes, ajustando la última cuota para saldo 0; verificar con el selftest del punto 4.1.
- [x] 1.4 Actualizar `cliente_saldo` y los totales (`cliente_total_pagado` y reportes) para usar `abonoInicial + suma(cuotas)` y descontar pagos; verificar que el saldo de un préstamo con solo el abono pagado coincide con la suma de cuotas pendientes.

## 2. Interfaz de usuario

- [x] 2.1 Pedir el interés anual en `accion_agregar_cliente` con validación de tasa `>= 0` y mostrar la cuota calculada; verificar creando un cliente y viendo la cuota resultante.
- [x] 2.2 Mostrar la tasa anual y las columnas interés/capital en "Gestionar pagos mensuales", "Visualizar pagos" y los reportes; verificar visualmente que las cifras cuadran con el desglose.

## 3. Persistencia

- [x] 3.1 Guardar `tasaAnual` del cliente y `interes`/`capital`/`saldo` de cada mes en `storage.c`; verificar que `prestamos.json` contiene los campos nuevos tras guardar.
- [x] 3.2 Cargar los campos nuevos con valor por defecto 0 cuando falten; verificar que un `prestamos.json` anterior (sin los campos) se carga sin errores.

## 4. Verificación

- [x] 4.1 Actualizar `run_selftest` para pasar la tasa (0 en el caso existente) y agregar un caso con interés mayor que cero; verificar `prestamos.exe selftest` imprime `SELFTEST OK`.
- [x] 4.2 Compilar con `build.ps1` (o `compilar.bat`) y verificar que genera `prestamos.exe` sin advertencias.
- [x] 4.3 Ejecutar `openspec validate calcular-cuota-interes --strict` y verificar que pasa.

## Workflow follow-up

- Archivar el cambio con `openspec archive calcular-cuota-interes` cuando la implementación esté revisada.
