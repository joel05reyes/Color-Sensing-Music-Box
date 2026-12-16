# Caja musical con sensor de color

[![Firmware](https://github.com/joel05reyes/Color-Sensing-Music-Box/actions/workflows/firmware.yml/badge.svg)](https://github.com/joel05reyes/Color-Sensing-Music-Box/actions/workflows/firmware.yml) ![ESP32](https://img.shields.io/badge/ESP32-DevKit%20V1-red) ![Altium](https://img.shields.io/badge/PCB-Altium%20Designer-gold) ![SolidWorks](https://img.shields.io/badge/CAD-SolidWorks-blue) ![License](https://img.shields.io/badge/License-MIT-green)

> *Music box that reads a colored tape wound between two reels and turns each color into notes, played through a buzzer or a flyback transformer. ESP32 firmware, custom PCB in Altium and a laser-cut enclosure in SolidWorks.*

En una caja musical clásica, un cilindro con púas define la melodía. Aquí la define una cinta de colores: pasa de un carrete a otro frente a un sensor TCS3200 y el ESP32 convierte cada color en una secuencia de notas.

Proyecto final de la asignatura de **prototipado** (Ingeniería Electrónica, Universidad Distrital Francisco José de Caldas, 2025). El prototipo se montó y funcionó con las dos salidas, bocina y *flyback*, usando el firmware original del curso.

![Vista 3D de la tarjeta](docs/img/pcb_3d.png)

> [!WARNING]
> **Alto voltaje.** Un transformador *flyback* puede producir varios kilovoltios y causar una descarga grave. La etapa de potencia tiene además [problemas en los valores documentados](#revisión-de-la-etapa-de-potencia): no la montes tal como aparece en el esquemático.

## Cómo funciona

```
cinta de colores ─▶ TCS3200 ─▶ ESP32 ─┬─▶ bocina
                                ▲     └─▶ etapa de potencia ─▶ flyback
              botón de modo ────┤
              selector de salida ┘
```

- **Modo color.** Mide la cinta con los filtros rojo, verde y azul del sensor, busca el color calibrado más cercano y repite su secuencia de tres notas. Si no reconoce el color, mantiene la última secuencia.
- **Modo automático.** Reproduce el tema del «Himno a la Alegría», de Beethoven. El botón cambia entre los dos modos.
- **Selector de salida.** Bocina, silencio o *flyback*.

| Color | Secuencia (Hz) |
|---|---|
| Rojo | 130 · 587 · 659 |
| Azul | 392 · 440 · 494 |
| Verde | 349 · 392 · 440 |
| Naranja | 294 · 330 · 349 |
| Amarillo | 659 · 698 · 784 |

Las notas del *flyback* se trasladan a un rango de 4 a 7 kHz. Se conserva su orden, pero no su afinación.

## Electrónica

Tarjeta de 118 × 74 mm, con las pistas en la cara inferior.

| Cara superior | Cara inferior |
|:---:|:---:|
| ![Cara superior](docs/img/pcb_superior.png) | ![Cara inferior](docs/img/pcb_inferior.png) |

| Pin del ESP32 | Función |
|---|---|
| 14, 27, 16, 4 | S0, S1, S2, S3 del TCS3200 |
| 17 | Salida del TCS3200 |
| 33 | Bocina |
| 32 | PWM de la etapa de potencia |
| 25 | Botón de modo |
| 34, 19 | Selector: bocina, *flyback* |

El ESP32 se alimenta por USB. La bornera J1 recibe los 8 V de la etapa de potencia.

![Esquemático](docs/img/esquematico.png)

Archivos: [esquemático](hardware/esquematico.pdf) · [plano de la tarjeta](hardware/plano_pcb.pdf) · [lista de materiales](hardware/lista_materiales.csv) · [proyecto de Altium](hardware/altium) · [Gerbers](hardware/gerbers)

### Revisión de la etapa de potencia

El montaje funcionó, pero los valores del esquemático no lo explican: es posible que en la placa se usaran otros y no quedaran registrados. Estos son los problemas que se encontraron al revisar el diseño documentado. **Los archivos de Altium y los Gerbers conservan el diseño original, sin corregir.**

| Problema | Consecuencia | Corrección propuesta |
|---|---|---|
| R6 (13 Ω) une los 8 V con el pin 32 | El pin del ESP32 soporta 3,3 V. Al ponerlo en bajo circularían unos 0,6 A | No montar R6 |
| Entre el pin 32 y la base del 2N2222 no hay resistencia | La corriente de base solo la limita el ESP32 | Agregar 1 kΩ en serie con la base |
| C1, C2 y C3 suman 300 nF a tierra en la línea del PWM | Deforman la señal y cargan el pin | Retirarlos de esa línea |
| R3 (4,7 Ω, 1 W) alimenta la compuerta del MOSFET | Para apagarlo, Q1 debería conducir cerca de 1,5 A, y la base recibe menos de 0,3 mA. El MOSFET podría no apagarse, y R3 disiparía unos 10 W | Cambiar Q1, M y R3 por un *driver* de compuerta |
| No hay red de protección para el primario del *flyback* | Los picos al cortar la corriente pueden dañar el MOSFET | Agregar una red RCD o un *snubber* |

Estas correcciones son una propuesta: no se han simulado ni probado. La bocina, el sensor y los controles no dependen de esta etapa.

## Mecánica

Caja de 156 × 176 × 106 mm, de paneles encajables para corte láser, con aberturas para la bocina, los ejes de los carretes y los controles. Cada carrete se arma apilando discos de 50 mm y 30 mm de diámetro.

![Planos de corte](docs/img/corte.png)

<img src="docs/img/carrete.png" width="320" alt="Modelo 3D del carrete">

Archivos en [`mecanica/`](mecanica): piezas y ensamblajes de SolidWorks, modelo 3D de la tarjeta (`pcb.step`) y planos DXF. El plano [`Caja.DXF`](mecanica/Caja.DXF) reúne todos los paneles. Los DXF incluyen un texto de la versión educativa de SolidWorks, que hay que borrar antes de cortar.

## Uso

1. Instala en el Arduino IDE el paquete **esp32 de Espressif, versión 3.x**.
2. Abre [`caja_musical.ino`](firmware/caja_musical/caja_musical.ino), elige **DOIT ESP32 DEVKIT V1** y carga el programa.
3. Calibra los colores: mide tu cinta y ajusta la tabla `COLORES`. Los valores dependen de la cinta, la distancia y la luz.

GitHub Actions compila el firmware en cada cambio.

## Limitaciones

- No se conservan fotos ni mediciones del montaje, ni los valores finales de los componentes de potencia.
- El firmware se reorganizó para publicarlo. Se corrigió la lógica del selector y del botón según el esquemático, se cambió la melodía y se mejoró la elección del color. Esta versión no se ha probado en la tarjeta; la que funcionó en el montaje fue la original.
- El verde y el naranja tienen rangos de calibración que se solapan, así que pueden confundirse.
- La detección usa umbrales fijos y no compensa los cambios de luz.

## Estructura

```
├── firmware/    Programa del ESP32
├── hardware/    Altium, Gerbers, planos y lista de materiales
├── mecanica/    Caja y carretes: SolidWorks, STEP y DXF
└── docs/img/    Imágenes de este documento
```

## Autores

[Joel Eduardo Reyes Barrios](https://github.com/joel05reyes) · [Elvis Salazar Méndez](https://github.com/elvico3) · Jesús Adrián Pérez Acuña. Universidad Distrital Francisco José de Caldas, Bogotá.

## Licencia y atribución

[MIT](LICENSE). **Si usas o te basas en este trabajo, menciona a sus autores** ([`CITATION.cff`](CITATION.cff)). Los modelos de SolidWorks se hicieron con la versión educativa, que no permite uso comercial.
