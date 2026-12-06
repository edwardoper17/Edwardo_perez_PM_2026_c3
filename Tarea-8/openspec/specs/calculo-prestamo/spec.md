# calculo-prestamo Specification

## Purpose

Define cómo el sistema calcula la cuota mensual de un préstamo de vehículo con interés anual y cómo construye la tabla de amortización, para que los montos que ve el usuario reflejen el costo real del financiamiento.

## Requirements

### Requirement: Cuota mensual con interés anual

El sistema SHALL calcular la cuota mensual usando amortización francesa (cuota fija) a partir del monto financiado, la tasa de interés anual y el número de meses.

#### Scenario: Préstamo con interés mayor que cero
- **WHEN** el monto financiado es 800000, la tasa anual es 18% y el plazo es 36 meses
- **THEN** la tasa mensual es 0.015 y la cuota mensual es aproximadamente 28921.92

#### Scenario: Préstamo sin interés
- **WHEN** la tasa de interés anual es 0
- **THEN** la cuota mensual es igual al monto financiado dividido entre el número de meses

### Requirement: Monto financiado

El sistema SHALL calcular el monto financiado como el precio de venta del vehículo menos el abono inicial.

#### Scenario: Abono inicial positivo
- **WHEN** el precio de venta es 1000000 y el abono inicial es 200000
- **THEN** el monto financiado es 800000

#### Scenario: Abono inicial igual al precio
- **WHEN** el abono inicial es igual o mayor al precio de venta
- **THEN** el monto financiado es 0 y la cuota mensual es 0

### Requirement: Tabla de amortización

El sistema SHALL generar una fila por cada mes del plazo, y cada fila SHALL registrar el interés del mes, el capital amortizado y el saldo restante, además del monto de la cuota.

#### Scenario: Desglose del primer mes
- **WHEN** el saldo inicial es 800000, la tasa mensual es 0.015 y la cuota es 28921.92
- **THEN** el interés del mes 1 es 12000.00, el capital amortizado es 16921.92 y el saldo resultante es 783078.08

#### Scenario: Última cuota
- **WHEN** se procesa la última cuota del plan
- **THEN** el saldo restante queda en 0 (dentro de un margen de redondeo de centavos)

### Requirement: Registro del interés anual del préstamo

El sistema SHALL permitir registrar la tasa de interés anual al crear un préstamo y SHALL rechazar tasas negativas.

#### Scenario: Alta con interés anual
- **WHEN** el usuario crea un préstamo e ingresa una tasa de interés anual de 18
- **THEN** la tasa se guarda en el préstamo y se usa en el cálculo de la cuota

#### Scenario: Tasa negativa
- **WHEN** el usuario ingresa una tasa de interés anual menor que 0
- **THEN** el sistema muestra un error y no crea el préstamo

### Requirement: Totales del préstamo con interés

El sistema SHALL calcular el total a pagar como el abono inicial más la suma de todas las cuotas, y SHALL calcular el saldo pendiente como el total a pagar menos los pagos realizados.

#### Scenario: Total a pagar incluye intereses
- **WHEN** un préstamo con cuota 28921.92 a 36 meses y abono inicial 200000 está registrado
- **THEN** el total a pagar es aproximadamente 1241188.99

#### Scenario: Saldo según pagos realizados
- **WHEN** el cliente ha pagado el abono inicial y algunas cuotas
- **THEN** el saldo pendiente refleja únicamente las cuotas aún no pagadas del plan

### Requirement: Retrocompatibilidad de datos existentes

El sistema SHALL cargar los préstamos guardados antes de este cambio, que no tienen tasa de interés, asignándoles una tasa de 0.

#### Scenario: Cargar préstamo sin campo de interés
- **WHEN** se carga un préstamo cuyo JSON no incluye la tasa de interés anual
- **THEN** el préstamo se carga con tasa 0 y su plan de pagos se interpreta como sin interés
