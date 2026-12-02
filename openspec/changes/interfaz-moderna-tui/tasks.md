# Tasks

## 1. Tema y banner

- [x] 1.1 Definir una paleta de colores centralizada (fondo, acento primario, acento secundario, texto, éxito, error) en `tui.c`; verificar que compila con `build.ps1`.
- [x] 1.2 Reescribir `tui_draw_header` para mostrar el banner de marca "Prestamos Eduardo" y el título de la pantalla; verificar visualmente al abrir un menú.

## 2. Cajas y menús

- [x] 2.1 Cambiar `tui_draw_box` a bordes redondeados (`╭ ╮ ╰ ╯`) usando la paleta; verificar visualmente que las cajas se ven redondeadas.
- [x] 2.2 Resaltar la opción seleccionada en `menu_draw_row` con fondo de acento y flecha `▸`; verificar moviendo la selección con flechas.
- [x] 2.3 Unificar la barra de ayuda inferior en `tui_menu` y `tui_pause` con el estilo del tema; verificar que las teclas se muestran legibles.

## 3. Adaptación al ancho

- [x] 3.1 Ajustar el banner y las cajas al ancho de la terminal (`tui_width`) para evitar desbordes; verificar en una ventana estrecha.

## 4. Verificación

- [x] 4.1 Compilar con `build.ps1` y verificar que genera `prestamos.exe` sin advertencias.
- [x] 4.2 Ejecutar `prestamos.exe` y revisar visualmente el banner y los colores; ejecutar `prestamos.exe selftest` y verificar `SELFTEST OK`.
- [x] 4.3 Ejecutar `openspec validate interfaz-moderna-tui --strict` y verificar que pasa.

## Workflow follow-up

- Archivar el cambio con `openspec archive interfaz-moderna-tui` cuando la implementación esté revisada.
