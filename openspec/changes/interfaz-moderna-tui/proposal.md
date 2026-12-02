# Proposal

## Why

La interfaz actual (módulo `tui.c`) es funcional pero visualmente plana: encabezado simple en texto plano, bordes de una línea y pocos acentos de color. Se quiere una apariencia más llamativa, moderna y coherente, con la marca visible como **"Prestamos Eduardo"**.

## What Changes

- Se muestra un **banner de marca** "Prestamos Eduardo" en el encabezado de todas las pantallas y menús.
- Se aplica un **tema visual moderno**: paleta de acentos de color consistente, bordes redondeados y títulos resaltados.
- La fila seleccionada de los menús se resalta con color de fondo y flecha indicadora; se añade una barra de ayuda/estado inferior con estilo.
- El estilo se centraliza en el módulo `tui.c` para que **todos** los menús y pantallas lo hereden, sin tocar la lógica de negocio ni los datos.
- Se respeta el ancho de la terminal (no se rompe en ventanas pequeñas).

## Capabilities

### New Capabilities

- `interfaz-tui`: presenta la marca "Prestamos Eduardo" y aplica un tema visual moderno y consistente a encabezados, menús, cajas y barras de estado.

### Modified Capabilities

<!-- Ninguna: el cambio es de presentación; no altera requisitos de cálculo de préstamo. -->

## Impact

- **Código**: `tui.c`/`tui.h` (encabezado/banner, paleta de colores, bordes de caja, menú y pausa). `main.c` no cambia de lógica, solo consume el tema.
- **Datos**: ninguno; no afecta `prestamos.json`.
- **Compatibilidad**: se mantiene C11, las APIs de `tui.h` y la compilación con MinGW/GCC.
