# OpenTyrian y OpenTyrian2000 para PSP

Adaptaciones nativas para PlayStation Portable. Ambas usan la GE para
presentar el juego y un sintetizador AdLib YM3812. Cada EBOOT corresponde a
una edición distinta de los datos de Tyrian.

## Instalación

Descargá el paquete correspondiente en [Releases](https://github.com/pc-master-sw/opentyrian-psp/releases).
Extraé su carpeta a `PSP/GAME` de la Memory Stick y poné los archivos extraídos
del juego en el subdirectorio `data`, junto a `EBOOT.PBP`. Abrí el título desde
el menú Juegos de una PSP con soporte para homebrew.

| Port | Carpeta en `PSP/GAME` | Datos |
| --- | --- | --- |
| OpenTyrian | `OPENTYRIAN` | [Tyrian 2.1](https://camanis.net/tyrian/tyrian21.zip) |
| OpenTyrian2000 | `opentyrian2000` | [Tyrian 2000](https://www.camanis.net/tyrian/tyrian2000.zip) |

Los paquetes de descarga contienen el programa y los avisos de licencia.
Actualizá una instalación existente copiando únicamente su `EBOOT.PBP`.

## Uso

- Cruceta o stick analógico para mover la nave. Cruz dispara.
- Círculo vuelve. Start o Cuadrado confirma los menús.
- Start + Select vuelve al menú de PSP.
- OpenTyrian2000 permite elegir **Setup → Graphics → Scaling Mode → Full Screen**.
  **Fit 4:3** conserva el encuadre original. El cambio queda guardado.
- En el aviso navideño de Tyrian 2000, elegí con izquierda o derecha y confirmá con Start.

## Compilar

Con Bash, Python 3, Make y [PSPDEV](https://github.com/pspdev/pspdev) con SDL2:

```sh
bash native/scripts/build.sh classic
bash native/scripts/build.sh 2000
```

La receta usa las revisiones fijadas y el sintetizador YM3812 que emplea
DOSBox PSP. Cada comando imprime `BUILD_OUTPUT` con la ruta del EBOOT. El
port para PSP usa música AdLib; las funciones de MIDI y red quedan fuera
de estos builds.

## Pruebas y créditos

La corrección del reloj de OpenTyrian2000 se verificó en una PSP física.
PPSSPP verificó además el modo Full Screen en menús y vuelo y su persistencia
al reiniciar. El OpenTyrian clásico se publica como port experimental.

[OpenTyrian](https://github.com/opentyrian/opentyrian) ·
[OpenTyrian2000](https://github.com/andyvand/opentyrian2000)
