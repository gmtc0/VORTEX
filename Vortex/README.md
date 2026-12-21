# VORTEX — Multi-Granular Effects Engine (MVP v0.1)

Plugin de efectos granulares en formato **VST3** (JUCE 8 + C++17), construido a partir del
*Documento de Concepto* de VORTEX. Esta es la **primera versión funcional (MVP)** descrita en la sección 13 del documento.

## Qué incluye

| Del documento (MVP) | Estado |
|---|---|
| Motor granular funcional | Hecho: granos con ventana, interpolación, pitch, reversa, pan |
| Módulos GRAIN, PORTAL, MORPH, FRACTURE | Hecho, cada uno con sus 5 controles del documento |
| Cadena modular: reordenar, duplicar, activar/bypass, quitar | Hecho (hasta 8 módulos, arrastrar y soltar) |
| Input, Output, Dry/Wet | Hecho (+ un MIX por módulo) |
| Quality Eco / Normal / High | Hecho (limita los granos simultáneos: 16 / 32 / 64) |
| Sincronización con el BPM del DAW | Hecho para FRACTURE (1/2 a 1/32 o libre) |
| Presets: guardar / cargar / aleatorizar | Hecho: 12 de fábrica, presets de usuario (.vortex), botón RANDOM |
| Visualizador en tiempo real | Hecho: forma de onda polar de la salida + un punto por cada grano real que lanza el motor |
| Seguridad de nivel | Limitador suave en la salida (nunca pasa de 0 dBFS) |
| Mono y estéreo, automatización del DAW | Hecho |

**Todavía no incluido** (fases 4-8 del documento): módulos VOID, FLOW, SHIFT, TEXTURE, SPACE, CHAOS,
modulación (LFO / envelope / secuenciador), macros, MIDI Learn, procesamiento paralelo, Chain Morphing,
A/B, sobremuestreo, Freeze/Panic y AU/AAX (AU se compila solo en macOS).

## Cómo funciona cada módulo

- **GRAIN** — nube granular clásica sobre un buffer circular: tamaño, densidad, posición de lectura hacia atrás, aleatoriedad y suavidad de la ventana (overlap).
- **PORTAL** — granos largos leídos **al revés** con un barrido de afinación que se resuelve (transition), filtro de apertura y un peine resonante con realimentación.
- **MORPH** — interpola de forma continua entre dos estados (Clean, Octave Up/Dn, Fifth Up, Reverse, Glass, Dark Cloud, Smear). Variation hace que cada grano esté en un punto distinto de la transformación.
- **FRACTURE** — corta el audio en rebanadas sincronizadas al tempo y las reorganiza (Stutter, Reverse, Shuffle, Ping-Pong, Scramble) con subdivisión, dispersión y reconstrucción. Es determinista: misma posición de reproducción = mismo resultado.

El orden importa: PORTAL → MORPH suena distinto a MORPH → PORTAL (hay un test que lo comprueba).

## Instalarlo en FL Studio (Windows) sin instalar nada: GitHub Actions

1. Crea una cuenta gratuita en github.com y un repositorio nuevo (privado está bien).
2. Sube **el contenido** de esta carpeta (que `CMakeLists.txt` quede en la raíz y exista `.github/workflows/build.yml`).
3. Entra a la pestaña **Actions**. El flujo *Build VORTEX* arranca solo (tarda ~10 min la primera vez).
4. Al terminar, abre la ejecución y descarga el artefacto **VORTEX-VST3-Windows**.
5. Descomprime y copia la carpeta **`VORTEX.vst3`** completa a `C:\Program Files\Common Files\VST3\`.
6. En FL Studio: *Options → Manage plugins → Find installed plugins*. VORTEX aparece en la lista; ábrelo en un slot de efecto del mezclador.

## Compilarlo tú mismo en Windows

Necesitas: Visual Studio 2022 (carga de trabajo «Desarrollo para el escritorio con C++»), CMake y Git.

```
cmake -S . -B build -DVORTEX_BUILD_TESTS=OFF
cmake --build build --config Release --target VORTEX_VST3
```
El resultado queda en `build\VORTEX_artefacts\Release\VST3\VORTEX.vst3`. La primera configuración descarga JUCE 8.0.6 de GitHub.
(También se genera una versión Standalone con `--target VORTEX_Standalone`, útil para probar sin FL Studio.)

## Probar el motor sin DAW

```
cmake -S . -B build && cmake --build build --target VortexEngineTest
./build/VortexEngineTest carpeta_de_salida
```
Comprueba que no hay NaN, que no hay clipping, que MORPH sube una octava de verdad, que FRACTURE al 0 % es transparente, que el orden cambia el sonido, y renderiza un WAV por cada preset de fábrica para que los escuches.

## Estructura

```
Source/VortexParams.h     parámetros, mapeos y textos (compartido motor/interfaz)
Source/VortexEngine.*     motor DSP en C++ puro (sin JUCE)
Source/FactoryPresets.h   presets de fábrica
Source/PluginProcessor.*  parámetros del DAW, estado, cadena, presets de usuario
Source/PluginEditor.*     interfaz y visualizador
Tests/                    test de audio del motor y test de integración del plugin
```

## Notas

- El plugin no añade latencia: FRACTURE y los módulos granulares generan material desde el pasado reciente. Con Dry/Wet al 100 % lo procesado entra con el retardo propio del efecto.
- Los presets de usuario se guardan en `Documentos\VORTEX Audio\VORTEX\Presets`.
- «VORTEX Audio» es el fabricante ficticio del documento de concepto.
