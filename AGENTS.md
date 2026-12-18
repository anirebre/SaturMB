# SaturMB - contexto del proyecto para agentes de IA

Plugin de audio **VST3 para Windows** (probado en FL Studio) escrito en **C++17 con JUCE 8.0.6** y CMake.
Es un saturador multibanda en paralelo inspirado en el concepto de Spectre (Wavesfactory) y con funciones de control
tomadas de la idea general de Saturn 2 (FabFilter). Idioma de la interfaz y de la documentacion: **espanol**.
El usuario no es programador de C++: explica los cambios en lenguaje sencillo y avisa de todo lo que no pudiste probar.

## Reglas importantes
1. **No copies codigo, algoritmos, graficos ni textos de FabFilter ni de Wavesfactory.** Implementa funciones equivalentes con algoritmos propios.
2. **Nunca subas** el manual de Saturn 2 (PDF), ni claves, tokens o archivos `.env` al repositorio.
3. **Hilo de audio:** en `processBlock` no se permite reservar memoria, usar `std::vector::push_back`, mutex, `new/delete`, E/S de archivos ni `juce::String`. Los parametros se leen con `std::atomic<float>*` (`getRawParameterValue`).
4. **Compatibilidad de presets y proyectos:** los IDs de parametros (`f1`, `g1`, `d1`...) y el orden de los estilos en `enum Algo` **no se pueden cambiar ni reordenar**. Los estilos nuevos se agregan **siempre al final** de la enum (antes de `NumAlgos`) y de `algoNames`. Parametros nuevos: usar un ID nuevo; si se cambia el significado de uno existente, subir la version de su `ParameterID`.
5. **Orden de construccion de la interfaz:** `setSize()` llama a `resized()`. Debe ir **al final** del constructor, cuando ya existen todos los componentes (esto ya causo un cierre del programa).
6. Textos con acentos en C++: usar escapes UTF-8 (`"C\xC3\xA1lido"`) o `juce::String::fromUTF8`.
7. Todo cambio de DSP debe pasar `Tests/dsp_test.cpp`. Si agregas una funcion al motor, agrega su prueba.
8. No cambies el runner de CI a `windows-latest` (ya trae un Visual Studio mas nuevo y rompio el generador "Visual Studio 17 2022"). Se usa `windows-2022`.

## Estructura
```
CMakeLists.txt              Proyecto JUCE (FetchContent de JUCE 8.0.6), formato VST3
.github/workflows/build.yml CI: test DSP en Linux + compilacion VST3 en windows-2022 + zip como artefacto (y release en tags v*)
Source/Dsp.h                Biquads RBJ (shelf/campana), respuesta en frecuencia. C++ puro, sin JUCE
Source/Saturators.h         17 algoritmos de saturacion (enum Algo, algoNames, class Saturator). C++ puro
Source/Engine.h             Motor: EQ paralelo 5 bandas -> diferencia -> saturacion/mezcla/tone/dinamica/nivel. C++ puro
Source/PluginProcessor.*    Parametros (APVTS), oversampling, presets de fabrica y de usuario, A/B, buffer de espectro
Source/PluginEditor.*       Interfaz: SaturMBContent (tamano fijo 900x860), SaturMBAudioProcessorEditor (ventana redimensionable con escala)
Tests/dsp_test.cpp          Pruebas numericas del motor (sin JUCE)
```

## Flujo de senal (por muestra, a la frecuencia sobremuestreada)
```
entrada -> ganancia de entrada -> [oversampling 1x/2x/4x/8x]
  para cada banda b (0..4):
     eq_b  = biquad(banda b: shelf grave, 3 campanas, shelf agudo)(x)
     d     = eq_b - x                       <- "diferencia": solo lo que el EQ anade
     (bypass? -> suma d limpio)  (mute / no solo? -> no suma nada)
     modo de canal: Stereo (L y R por separado), Mid (solo mid), Side (solo side)
     sat   = Saturator.process(estilo, d, drive_lineal)   (compensa nivel: sale / drive)
     w     = d + mezcla_banda * (sat - d)
     w     = 4 filtros Tone (graves 120 Hz, medios 900 Hz, agudos 4 kHz, presencia 10 kHz)
     w    *= dinamica(banda) * nivel(banda)
     suma += w
  salida = x + mezcla_global * suma
-> [downsample] -> ganancia de salida -> buffer de espectro para el analizador
```
Los parametros se suavizan cada 32 muestras (`SaturEngine::advance`). Los coeficientes de los filtros solo se recalculan si algo cambio.

## Parametros (APVTS, id = prefijo + numero de banda 1..5)
`f` frecuencia, `g` ganancia del EQ (0..15 dB), `q`, `a` estilo (choice), `c` canal (choice),
`d` drive (0..36 dB), `l` nivel (-60..+12, -60 = silencio), `x` mezcla de banda (0..100 %),
`y` dinamica (-1 gate .. +1 compresor), `tb/tm/tt/tp` tone (+-12 dB), `so/mu/by` solo/mute/bypass.
Globales: `input`, `output`, `mix`, `os` (calidad: Normal/2x/4x/8x).
La lista esta en `PluginProcessor.h` (`namespace ids`) y se crea en `createLayout()`.

## Como compilar y probar
**Prueba rapida del motor (cualquier PC con g++/clang/MSVC, sin JUCE):**
`g++ -std=c++17 -O2 -Wall -ISource Tests/dsp_test.cpp -o dsp_test && ./dsp_test` (debe terminar en `OK`).

**Plugin completo en Windows:** instalar Visual Studio 2022 (carga "Desarrollo de escritorio con C++") y CMake, luego:
```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target SaturMB_VST3 --parallel
```
El resultado queda en `build\SaturMB_artefacts\Release\VST3\SaturMB.vst3` (carpeta). Copiarla a `C:\Program Files\Common Files\VST3\`.
La primera configuracion descarga JUCE (varios minutos).

**Sin compilar localmente:** cada push a `main` compila en GitHub Actions; descargar el artefacto `SaturMB-VST3-Windows` del run.
Si el CI falla, el usuario puede pegar el error del paso rojo.

**Linux (solo para comprobar que compila):** `cmake -B build && cmake --build build --target SaturMB_VST3` (necesita libx11, freetype, alsa, gl, xrandr, xinerama, xcursor).

## Checklist antes de dar algo por terminado
- [ ] `dsp_test` termina en `OK`.
- [ ] Compila (CI en verde o build local).
- [ ] Se abre el plugin sin cerrar el programa y los knobs/boton nuevos responden.
- [ ] Ningun parametro existente cambio de ID, rango o significado sin avisar.
- [ ] README actualizado si cambia una funcion visible.
- [ ] Dices claramente que no se pudo escuchar el resultado (el agente no oye audio): el usuario debe probar en FL Studio.

## Estado actual (v2)
Hecho: EQ paralelo 5 bandas; 17 estilos; Drive, Mezcla, Nivel, Dinamica y Tone por banda; Solo/Mute/Bypass; canal Stereo/Mid/Side;
oversampling 2x/4x/8x; 8 presets de fabrica + presets de usuario (`%APPDATA%\SaturMB\Presets\*.xml`) + A/B;
analizador de espectro (FFT 2048); ventana redimensionable (proporcion fija, escala guardada en el estado) con selector de tamano 50-125 % en la cabecera (por si la esquina queda fuera de la pantalla); tamano inicial = ajuste a la pantalla con margen amplio (max 85 %).

Incierto / hay que afinar de oido (el usuario debe probar en FL Studio):
- Umbrales y tiempos de la dinamica (`BandDynamics` en `Engine.h`: compresor umbral -20 dB, gate -50..-20 dB).
- Carácter de los 6 estilos nuevos (Ampli, Transformador, Foldback, Difuso, Octava Abajo, Destruir) y del drive por defecto (10 dB).
- Los 8 presets de fabrica estan escritos "a ojo" en `loadFactoryPreset`.
- Los menus emergentes (estilo, presets) no se escalan con el tamano de la ventana.

## Ideas pendientes (de mas a menos valor/esfuerzo, inspiradas en la documentacion de Saturn 2)
1. **Feedback por banda** (realimentacion con frecuencia de resonancia ajustable; modo "sin restriccion" que puede autooscilar).
2. **Pan de Drive y de Nivel** entre canales L/R (o M/S) por banda.
3. **Mas estilos** (variantes de ampli americano/britanico, mas cintas y valvulas) y ajuste fino de los actuales.
4. **Modo de calidad "Superb" 32x** y **fase lineal** opcional del EQ.
5. **Navegador de presets** con carpetas, borrar/renombrar, y presets por seccion (guardar una sola banda).
6. **Deshacer / rehacer** y atajos: Ctrl+clic reinicia, Shift afina, escribir "1k" o "50%" en los campos de texto.
7. **Modulacion**: LFO sincronizado al tempo, seguidor de envolvente, controlador XY, fuentes MIDI; arrastrar y soltar sobre un parametro.
8. **MIDI learn.**
9. Mas bandas (hasta 6) con crossover de pendiente ajustable en lugar de EQ en paralelo (es una arquitectura distinta: valorar como modo adicional).
10. Medidores de entrada/salida y tooltips con el nombre de cada parametro.

## Estilo de trabajo preferido por el usuario
- Hacer cambios pequenos y verificables; subir a `main` con mensajes de commit claros en espanol.
- Antes de un cambio grande (por ejemplo la modulacion), proponer un plan corto y preguntar.
- Mantener la estetica: fondo azul marino, gradiente magenta -> violeta -> azul -> cian por banda (`ui::bandColour`), puntos blancos arrastrables.
