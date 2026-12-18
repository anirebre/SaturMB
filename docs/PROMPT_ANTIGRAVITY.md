# Prompt para Antigravity (SaturMB)

Abre la carpeta del proyecto (clonada de https://github.com/anirebre/SaturMB) como workspace y pega el texto de abajo.
Completa solo lo que está entre [CORCHETES].

La compilación oficial se hace en **GitHub Actions** al hacer push a `main`: no necesitas instalar Visual Studio ni CMake. Solo necesitas Git y tener iniciada tu sesión de GitHub en el equipo para que el agente pueda hacer push.

---

Actúa como desarrollador de plugins de audio (C++, JUCE, DSP). Soy principiante: explícame en español y en lenguaje sencillo.

El proyecto YA EXISTE en este repositorio: SaturMB, un plugin VST3 para FL Studio en Windows (JUCE 8 + CMake). Lee primero `AGENTS.md` (reglas, arquitectura, flujo de señal, cómo compilar, checklist y pendientes) y `README.md`. Vamos a CONTINUAR el desarrollo, no a empezar de cero.

1. DATOS DEL PROYECTO
- Nombre: SaturMB
- Tipo: efecto (estéreo)
- Qué hace: saturador multibanda en paralelo. Un EQ de 5 bandas en paralelo (shelf grave, 3 campanas, shelf agudo) se compara con la señal original; la diferencia se satura con un algoritmo distinto por banda y se suma a la señal seca.
- Plugins de referencia: Spectre (Wavesfactory) para el concepto; Saturn 2 (FabFilter) solo como inspiración de funciones de control.
- Documentación: manual de Saturn 2 (lo tengo en mi PC: [RUTA o "te lo pego por secciones"]). Sus ideas ya están resumidas en `AGENTS.md`.
- Capturas: imagen de inspiración visual de Spectre [ADJUNTA o "no la tengo a mano"]. La interfaz actual de SaturMB está en el repositorio.
- Audios originales y procesados: no tengo.
- Mi Windows y FL Studio: [VERSIONES]
- Mi computadora de desarrollo: [SISTEMA]. NO tengo Visual Studio ni CMake y no quiero instalarlos: la compilación es en GitHub.
- Mi pantalla: [RESOLUCIÓN, p. ej. 1366x768] y escala de Windows [100 % / 125 % / 150 %].

2. OBJETIVO Y LÍMITES
Plugin original. No copies ni descompiles código de FabFilter ni de Wavesfactory, y no uses sus nombres, logos, presets, imágenes ni interfaz. Implementa funciones equivalentes con algoritmos propios.

3. PARÁMETROS (ya existen; no cambiar IDs ni orden de los estilos)
Por banda 1..5: Frecuencia (20–20000 Hz) | Ganancia EQ (0–15 dB) | Q (0.1–10, inicial 0.71) | Estilo (17 opciones, inicial Tubo) | Canal (Stereo/Mid/Side) | Drive (0–36 dB, inicial 10) | Nivel (-60 a +12 dB, inicial 0) | Mezcla (0–100 %, inicial 100) | Dinámica (-1 gate a +1 compresor, inicial 0) | Tone graves/medios/agudos/presencia (±12 dB) | Solo | Mute | Bypass.
Globales: Entrada y Salida (±24 dB) | Mezcla (0–100 %) | Calidad (Normal/2x/4x/8x).
Valores iniciales de frecuencia/ganancia de las bandas: 42.08 Hz/6 dB, 164 Hz/6 dB, 632.5 Hz/9 dB, 2.46 kHz/6 dB, 9.6 kHz/6 dB.

4. FLUJO DE SEÑAL
Entrada → ganancia → [oversampling] → por banda: EQ − original = diferencia → saturación (con drive y compensación de nivel) → mezcla de banda → 4 filtros Tone → dinámica → nivel → suma → mezcla global con la señal seca → [downsample] → ganancia de salida. Detalle en `AGENTS.md`.

5. ESTÉTICA
- Fondo azul marino, gradiente magenta → violeta → azul → cian por banda, puntos blancos arrastrables sobre curvas rellenas, tabla de valores, perillas de arco fino. Ventana legible y redimensionable (ya lo es, con proporción fija).
- Mantener esta línea visual en todo lo nuevo.

6. PRIORIDAD
- Versión 1 (HECHA, pendiente de afinar de oído): 17 estilos, Drive/Mezcla/Nivel/Dinámica/Tone/Solo/Mute/Bypass por banda, presets y A/B, espectro, calidad elegible, ventana redimensionable.
- Ahora quiero: [1 A 3 FUNCIONES. Ejemplos de la lista de pendientes de `AGENTS.md`: Feedback por banda, Pan de Drive y Nivel, más estilos, navegador de presets, undo/redo, modulación (LFO/envolvente)].
- Después: el resto de la lista de pendientes.

7. REQUISITOS TÉCNICOS (verifica que se siguen cumpliendo)
- C++17, JUCE y CMake; VST3 Windows 64 bits.
- Workflow de GitHub Actions que compila y entrega el .vst3 (ya existe; usa `windows-2022`, no `windows-latest`).
- Parámetros automatizables y guardados con el proyecto (APVTS).
- Sin reservar memoria, bloquear ni acceder a archivos en el hilo de audio.
- Suavizado de parámetros para evitar clics.
- Estéreo, distintas frecuencias de muestreo y tamaños de buffer.
- `setSize()` siempre al final del constructor del editor.
- **Compilación en GitHub:** la versión compilada se obtiene solo con GitHub Actions. Tras cada etapa: haz commit y push a `main`, espera el resultado del workflow, léelo y, si falla, explícame la causa y corrígelo antes de pedirme más pruebas. Dime exactamente qué run y qué artefacto descargar. No me pidas instalar herramientas de compilación.
- **Tamaño de la interfaz:** debe verse COMPLETA en 1366x768 (verifícalo con una captura a escala 0.6), mantener el selector de tamaño de la cabecera y abrir ajustada a mi pantalla con margen amplio. Nunca agrandes la ventana de diseño (900x860) sin avisarme: reorganiza los controles.

8. FORMA DE TRABAJAR
a) Primero (sin escribir código): confirma que leíste el proyecto resumiéndome en 5 líneas el motor; ejecuta `Tests/dsp_test.cpp` si hay un compilador de C++ en mi equipo (si no, confirma que el trabajo `dsp-test` de GitHub Actions está en verde); y entrégame, para la mejora que pedí, la lista de funciones, los parámetros nuevos (nombre | mín | máx | inicial | unidad), el cambio en el flujo de señal y un plan por etapas. Separa lo CONFIRMADO por los archivos y el código de lo SUPUESTO. Espera mi aprobación.
b) No inventes datos. Si no puedes leer un archivo o falta algo importante, dímelo y pregunta.
c) Implementa una función a la vez, con commits pequeños y claros en español.
d) En cada etapa indica qué archivos cambiaste, confirma que GitHub Actions compiló en verde (o explica el error) y dime cómo probarlo en FL Studio (qué artefacto descargar y dónde copiarlo).
e) Nunca digas que algo funciona si no lo probaste. Separa lo comprobado (pruebas numéricas, compilación) de lo pendiente (el sonido: lo pruebo yo en FL Studio).
f) Si hay un error, explica la causa antes de corregirlo.
g) No cambies IDs de parámetros ni el orden de los estilos (rompe presets y proyectos). Los estilos nuevos van al final.

9. CRITERIO DE TERMINADO
Compila en GitHub Actions (en verde), carga en FL Studio, se ve completo en mi pantalla, produce el resultado esperado, no genera clics ni cierres, y conserva los ajustes al reabrir el proyecto. Las pruebas en FL Studio las haré yo y te diré el resultado.

Empieza por el paso 8a. No escribas código todavía.
