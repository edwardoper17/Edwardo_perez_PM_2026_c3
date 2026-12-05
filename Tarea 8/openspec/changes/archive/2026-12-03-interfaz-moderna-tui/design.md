# Design

## Context

Ver `proposal.md - Why`. La UI se dibuja con secuencias ANSI en `tui.c` (256 colores vía `\x1b[38;5;Nm`), con `tui_draw_header`, `tui_draw_box`, `tui_menu` y `tui_pause`. `main.c` usa `tui_menu` y los helpers `out_line`/`out_color` para el resto. Hay soporte de VT habilitado en `tui_init`.

## Goals / Non-Goals

**Goals:**
- Encabezado/banner con la marca "Prestamos Eduardo" y acentos de color coherentes.
- Bordes redondeados, selección de menú resaltada y barra de ayuda inferior con estilo.
- Cambios concentrados en `tui.c`/`tui.h`, sin tocar lógica ni datos.

**Non-Goals:**
- No se cambia el layout de la lógica (acciones, formularios) ni el modelo de datos.
- No se introduce ninguna biblioteca gráfica nueva ni dependencias externas.
- No se agregan gráficos de imagen; todo es texto/ANSI.

## Decisions

- **Paleta centralizada.** Se definen constantes de color (fondo, acento primario, acento secundario, texto, éxito, error) en `tui.c`. Alternativa: colores dispersos por `main.c`; se descarta para mantener coherencia y facilitar cambios.
- **Banner de marca.** `tui_draw_header` se reescribe para dibujar una franja destacada con "Prestamos Eduardo" y el título de la pantalla debajo; se agrega una función de banner reutilizable. Alternativa: una sola línea de texto; se descarta por menos vistosa.
- **Bordes redondeados.** `tui_draw_box` usa las esquinas redondeadas Unicode (`╭ ╮ ╰ ╯`). Alternativa: doble línea; se prefiere redondeado para un look moderno.
- **Selección de menú.** `menu_draw_row` pinta la fila seleccionada con fondo de acento y flecha `▸`. Alternativa: solo cambio de color de texto; se descarta por menor contraste.
- **Barra de ayuda.** El pie de `tui_menu` y `tui_pause` usan un estilo unificado (fondo oscuro + texto atenuado). Alternativa: sin barra; se descarta por usabilidad.
- **Ancho adaptable.** Ya existe `tui_width`; las cajas siguen reduciéndose con los límites actuales y el banner recorta/ajusta al ancho.

## Risks / Trade-offs

- **Compatibilidad de glifos/ANSI en consolas antiguas.** → Se mantiene la ruta ANSI/UTF-8 ya usada; si el terminal no soporta esquinas redondeadas, se degradan a caracteres visibles.
- **Contraste en temas de consola claros.** → Usar colores de fondo explícitos para asegurar legibilidad.
- **Legibilidad de la marca en ventanas muy angostas.** → El banner se ajusta/trunca al ancho disponible.
