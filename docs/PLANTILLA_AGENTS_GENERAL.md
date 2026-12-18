# AGENTS.md - plantilla general para plugins de audio (VST3 / JUCE / CMake)

> Copia este archivo a la raíz del repositorio y completa los campos [ENTRE CORCHETES].
> Los agentes de IA (Antigravity, Claude Code, Codex, etc.) lo leen solos. Mantenlo corto y actualizado:
> es la memoria del proyecto entre sesiones. Si pasa de ~20 KB, mueve el detalle a `docs/` y enlázalo.

## 1. Proyecto
- **Nombre:** [NOMBRE]
- **Tipo:** [efecto / instrumento]
- **Qué hace:** [2-3 líneas]
- **Referencia (solo inspiración de funciones):** [PLUGIN, FABRICANTE]
- **Stack:** C++17, JUCE [VERSIÓN FIJA], CMake, formato VST3, Windows 64 bits (probado en FL Studio [VERSIÓN]).
- **Idioma de la interfaz y la documentación:** [español]
- **Usuario:** principiante en C++. Explica en lenguaje sencillo, di siempre qué archivos cambiaste y cómo probarlo.

## 2. Reglas que no se rompen
**Legales**
1. No copies ni imites código, algoritmos, presets, gráficos, textos, nombre, logo ni interfaz exacta de otro producto. Implementa funciones equivalentes con algoritmos propios.
2. Nunca subas al repositorio manuales con derechos, claves, tokens ni archivos `.env`. Los PDF están en `.gitignore`.
3. JUCE se usa bajo AGPLv3 o licencia comercial: avisa al usuario si va a distribuir el plugin.

**Hilo de audio** (`processBlock` y todo lo que llame)
4. Prohibido: reservar o liberar memoria (`new`, `delete`, `push_back`, `resize`), mutex o esperas, E/S de archivos, `juce::String`, `std::function` que reserve, logs.
5. Parámetros: leer con `std::atomic<float>*` (`getRawParameterValue`) y suavizar los continuos (sin clics).
6. Proteger contra denormales (`juce::ScopedNoDenormals`) y garantizar que ninguna entrada produce NaN ni infinitos.
7. Funcionar de 44.1 a 192 kHz y con buffers de 1 a 4096 muestras (incluidos tamaños impares). Si se usa oversampling o hay retardo, informar la latencia con `setLatencySamples`.

**Compatibilidad**
8. IDs de parámetros: estables para siempre. No cambiar, renombrar ni reordenar IDs, rangos ni listas de opciones (rompe proyectos y presets). Lo nuevo se agrega **al final** con ID nuevo; si cambia el significado de uno existente, subir la versión de su `ParameterID`.
9. El estado se guarda con `getStateInformation` / `setStateInformation` (APVTS), incluido el tamaño de la ventana.

**Interfaz**
10. `setSize()` va **al final** del constructor del editor, cuando ya existen todos los componentes (si no, `resized()` usa punteros nulos y el programa se cierra al abrir el plugin).
11. **La interfaz debe verse COMPLETA en una laptop de 1366x768** (Windows al 100-125 %); es un error ya vivido: la parte de abajo quedaba fuera de la pantalla. Reglas: (a) tamaño inicial = ajuste a la pantalla con margen amplio (el anfitrión añade barra de título y bordes): `min(0.85, (alto_útil-200)/alto_diseño, (ancho_útil-80)/ancho_diseño)`, nunca menos de 0.5; (b) siempre un **selector de tamaño** (50 %-125 %) en la cabecera, porque la esquina para arrastrar puede quedar fuera de la pantalla; (c) diseño de unos 900x860 como máximo: si crece, reorganizar controles en lugar de agrandar; (d) verificar con una captura a escala 0.6. La ventana es redimensionable con proporción fija y recuerda su tamaño. Patrón: un componente de contenido de tamaño de diseño fijo + `setTransform(AffineTransform::scale(s))` en el editor. Leer la escala guardada **antes** de `setResizeLimits` (que dispara `resized()` y la sobrescribe).
12. Controles ligados a parámetros con attachments. Al cambiar el parámetro al que apunta un control: `attachment.reset()` primero y luego crear el nuevo. En `ComboBox`, agregar los items antes de crear el `ComboBoxAttachment`.
13. Ventanas modales: usar versión asíncrona (`AlertWindow` con callback, `PopupMenu::showMenuAsync`); en plugins no se permiten bucles modales.
14. Textos con acentos en C++: escapes UTF-8 (`"C\xC3\xA1lido"`) o `juce::String::fromUTF8`.

**Proceso**
15. Una función a la vez, con commits pequeños y claros en español. Antes de un cambio grande (arquitectura, dependencias, cambiar IDs) propón un plan corto y espera el OK.
16. **Nunca digas que algo funciona si no lo probaste.** Separa siempre COMPROBADO (con qué prueba) de PENDIENTE. El agente no oye audio: el sonido lo prueba el usuario en FL Studio.
17. Si hay un error, explica la causa antes de corregirlo. No inventes datos: si falta algo, pregunta (máximo 3 preguntas a la vez).

## 3. Estructura recomendada
```
CMakeLists.txt                Proyecto JUCE (FetchContent con versión fija), VST3
.github/workflows/build.yml   CI (ver sección 5)
AGENTS.md                     Este archivo
README.md                     Qué hace, controles, cómo instalar (para el usuario)
Source/Dsp*.h / Engine.h      Motor de audio en C++ puro, SIN JUCE (probable con un test normal)
Source/PluginProcessor.*      Parámetros (APVTS), bloque de audio, estado, presets
Source/PluginEditor.*         Interfaz (contenido de tamaño fijo + ventana escalable)
Tests/dsp_test.cpp            Pruebas numéricas del motor
docs/                         Notas largas, prompts, decisiones
```
Regla de oro: **el DSP no depende de JUCE.** Así se prueba en cualquier PC y el agente puede verificarlo solo.

## 4. Cómo compilar y probar
**Prueba rápida del motor (sin JUCE, cualquier compilador):**
`g++ -std=c++17 -O2 -Wall -ISource Tests/dsp_test.cpp -o dsp_test && ./dsp_test` (debe terminar en `OK`).

**Flujo normal: la compilación oficial es en GitHub Actions** (el usuario no necesita instalar nada):
1. Probar lo posible localmente (`dsp_test`; compilar en Linux si el entorno lo permite).
2. `git commit` + `git push` a `main`: el CI compila el .vst3 de Windows.
3. Revisar la pestaña **Actions** (o `gh run list` / `gh run watch` si hay sesión de `gh`). Si falla: leer el log del paso en rojo, explicar la causa y corregir antes de pedir más pruebas.
4. Decirle al usuario qué run y qué artefacto descargar, y copiar la carpeta `.vst3` a `C:\Program Files\Common Files\VST3\` con FL Studio cerrado.
5. Versión estable: `git tag vX.Y.Z && git push --tags` (crea una Release con el zip).

**(Opcional) Plugin completo en Windows:** Visual Studio 2022 (carga "Desarrollo de escritorio con C++") + CMake 3.22+:
```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target [NOMBRE]_VST3 --parallel
```
Resultado: `build\[NOMBRE]_artefacts\Release\VST3\[NOMBRE].vst3` (es una **carpeta**). Cópiala a
`C:\Program Files\Common Files\VST3\` (no a `Steinberg\VstPlugins`, que es de VST2) y en FL Studio:
*Options > Manage plugins > Find installed plugins*. Los efectos aparecen en *Installed > Effects*.

**Comprobar que compila en Linux (opcional, para agentes en la nube):** necesita libx11, freetype, alsa, gl, xrandr, xinerama, xcursor.
**Captura de la interfaz sin pantalla:** un pequeño programa de prueba que cree el editor, procese unos bloques de audio y llame a `createComponentSnapshot`, ejecutado con `xvfb-run`. Si se cierra, `gdb -batch -ex run -ex bt` da la causa.

### Pruebas mínimas del motor (`Tests/dsp_test.cpp`)
- Con el efecto "limpio" o neutro, la ganancia es la esperada.
- Cada algoritmo/modo: salida finita, sin componente continua, nivel acotado.
- Cada control hace lo que dice (más de X, menos de Y; en su extremo, silencio o neutro).
- Automatización extrema (cambiar todos los parámetros muy seguido): sin NaN.
- Instrumento: nota on/off sin clics, polifonía, robo de voces, sin notas colgadas.

## 5. CI (GitHub Actions)
- Dos trabajos: (1) prueba del motor en `ubuntu-latest`; (2) compilación VST3 en **`windows-2022`** (nunca `windows-latest`: ya trae un Visual Studio más nuevo y no encuentra el generador "Visual Studio 17 2022").
- Empaquetar `[NOMBRE].vst3` en un `.zip` y subirlo como artefacto; publicar una Release cuando se crea un tag `v*`.
- Se dispara en `push` a `main`, en `pull_request` y a mano (`workflow_dispatch`).
- Las advertencias de "Node.js 20 deprecated" son avisos de GitHub, no errores.

## 6. Específico por tipo
**Efecto:** bypass limpio, mezcla seco/húmedo, ganancia de entrada y salida, mono y estéreo, latencia informada, sin clics al activar/desactivar.
**Instrumento:** entrada MIDI, polifonía con robo de voces, envolventes con liberación sin clics, pitch bend, sustain (CC64), All Notes Off, velocidad, afinación y glide si aplica; sin notas colgadas aunque se pare el transporte.

## 7. Lista de verificación antes de dar algo por terminado
- [ ] `dsp_test` termina en `OK` (y se agregó la prueba de lo nuevo).
- [ ] Compila: el CI de GitHub Actions está en verde después del push.
- [ ] La interfaz abre sin cerrar el programa y los controles nuevos responden.
- [ ] La interfaz entra completa en 1366x768 (captura a escala 0.6, sin recortes) y el selector de tamaño funciona.
- [ ] Ningún ID, rango ni lista de opciones existente cambió sin avisar.
- [ ] README y este archivo actualizados.
- [ ] Informado qué se comprobó y qué queda para probar en FL Studio.
- [ ] Criterio de terminado: carga en FL Studio, produce el resultado esperado, sin clics ni cierres con automatización fuerte, cambios de buffer o de frecuencia de muestreo, y conserva ajustes y tamaño al reabrir el proyecto.

## 8. Estado actual
**Hecho:** [LISTA]
**Comprobado:** [con qué pruebas]
**Incierto / por afinar de oído:** [LISTA: umbrales, carácter del sonido, presets...]
**Problemas conocidos:** [LISTA]

## 9. Pendientes (más valor/esfuerzo primero)
1. [FUNCIÓN]
2. [FUNCIÓN]
3. [FUNCIÓN]

## 10. Estética
[Colores, estilo, tipo de controles, imagen de inspiración y qué mantener en todo lo nuevo.]

## 11. Registro de decisiones
| Fecha | Decisión | Motivo |
|---|---|---|
| [AAAA-MM-DD] | [p. ej. "Estilos nuevos siempre al final de la enum"] | [Compatibilidad con presets] |
