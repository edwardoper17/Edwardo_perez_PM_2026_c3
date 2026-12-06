# interfaz-tui Specification

## Purpose

Define la presentación visual de la aplicación de préstamos: la marca "Prestamos Eduardo" y un tema moderno y coherente aplicado a encabezados, menús, cajas y barras de estado, para que la experiencia sea más atractiva sin afectar la lógica de negocio.

## Requirements

### Requirement: Marca Prestamos Eduardo

La aplicación SHALL mostrar el texto exacto "Prestamos Eduardo" como marca en el encabezado de todas las pantallas y menús.

#### Scenario: Encabezado con la marca
- **WHEN** el usuario abre cualquier menú o pantalla de la aplicación
- **THEN** el encabezado muestra el texto "Prestamos Eduardo"

### Requirement: Tema visual moderno y consistente

La aplicación SHALL aplicar una paleta de acentos de color consistente y bordes redondeados a las cajas de los menús y pantallas.

#### Scenario: Estilo uniforme entre pantallas
- **WHEN** el usuario navega entre distintos menús
- **THEN** las cajas, títulos y colores de acento mantienen el mismo estilo en todos ellos

### Requirement: Selección de menú resaltada

El menú SHALL resaltar la opción actualmente seleccionada con un color de fondo de acento y un indicador visual de flecha.

#### Scenario: Moverse por el menú
- **WHEN** el usuario mueve la selección con las flechas arriba/abajo
- **THEN** la opción seleccionada se muestra con fondo de acento y una flecha, y las demás sin resaltado

### Requirement: Barra de ayuda inferior

La aplicación SHALL mostrar en la parte inferior una barra con las teclas de navegación disponibles, con estilo diferenciado.

#### Scenario: Ayuda visible en el menú
- **WHEN** el usuario está en un menú
- **THEN** la barra inferior muestra las teclas para mover, seleccionar y volver

### Requirement: Adaptación al ancho de la terminal

La aplicación SHALL ajustar el ancho de las cajas y del banner al ancho de la terminal para evitar desbordes en ventanas pequeñas.

#### Scenario: Terminal estrecha
- **WHEN** la ventana de la terminal es más angosta que el ancho de diseño de una caja
- **THEN** la caja se reduce para caber dentro del ancho disponible sin desbordar
