# Plantilla general de prompt para crear cualquier plugin VST (efecto o instrumento)

Pégala en Antigravity (u otro agente) en un repositorio con `AGENTS.md` (ver `PLANTILLA_AGENTS_GENERAL.md`). Completa lo que está entre [CORCHETES].

---

Actúa como desarrollador de plugins de audio (C++, JUCE, DSP). Soy principiante: explícame en español y en lenguaje sencillo, sin jerga innecesaria.

0. CÓMO ES ESTA SESIÓN
[PROYECTO NUEVO / CONTINUAR UNO EXISTENTE en este repositorio]. Si existe, lee primero AGENTS.md y README.md. Si no existe AGENTS.md, créalo al terminar la etapa 1 (arquitectura, reglas, cómo compilar, estado y pendientes) y mantenlo actualizado: es la memoria del proyecto.

1. DATOS DEL PROYECTO
- Nombre: [NOMBRE]
- Tipo: [efecto / instrumento]
- Qué debe hacer: [DESCRIPCIÓN EN MIS PALABRAS]
- Plugin de referencia: [NOMBRE, FABRICANTE, VERSIÓN, o "ninguno"]
- Documentación: [MANUAL / ENLACE / "no tengo"]
- Capturas de sus pantallas: [ADJUNTAS / "no tengo"]
- Audios originales y procesados, con sus ajustes: [ADJUNTOS / "no tengo"]
- Mi Windows y FL Studio: [VERSIONES]
- Mi computadora: [SISTEMA]. NO tengo Visual Studio ni CMake y no quiero instalarlos: la compilación es en GitHub.
- Mi pantalla: [RESOLUCIÓN, p. ej. 1366x768] y escala de Windows [100 % / 125 % / 150 %].

2. OBJETIVO Y LÍMITES
Crea un plugin ORIGINAL con las mismas funciones principales que la referencia. No copies, descompiles ni imites código, algoritmos, presets, imágenes, textos, nombre, logo ni interfaz exacta de nadie. Implementa funciones equivalentes con algoritmos propios. Si algo de la referencia no se puede saber sin copiar, dímelo y propón una alternativa propia. Avísame de las licencias (JUCE es AGPLv3 o comercial: si distribuyo el plugin, hay que publicar el código o comprar licencia).

3. PARÁMETROS (nombre | mín | máx | inicial | unidad | ¿se suaviza?)
[COMPLETAR o "desconocido: propónmelos y márcalos como SUPUESTOS"]

4. FLUJO DE SEÑAL (o, si es instrumento, generación de sonido)
[COMPLETAR o "desconocido: propónlo"]

5. ESTÉTICA Y TAMAÑO
- Imagen de inspiración: [ADJUNTA / "no tengo"]
- Colores y estilo: [DESCRIPCIÓN]
- Controles: [perillas, deslizadores, medidores, gráficos]
- La interfaz debe verse COMPLETA en mi pantalla (como mínimo una laptop de 1366x768): ya me pasó que la parte de abajo quedaba fuera. Por eso: (a) tamaño inicial ajustado a la pantalla con margen amplio, porque FL Studio añade barra de título y bordes (nunca más del 85 %); (b) un selector de tamaño (50 %–125 %) siempre visible en la cabecera, sin depender de arrastrar la esquina; (c) diseño de unos 900x860 como máximo: si hay más controles, reorganízalos en vez de agrandar; (d) ventana redimensionable con proporción fija; (e) el tamaño se guarda con el proyecto.
- Verifica el tamaño con una captura de la interfaz a escala 0.6 antes de darlo por terminado.

6. PRIORIDAD
- Versión 1: [1 A 3 FUNCIONES]
- Después: [RESTO, en orden de importancia]

7. REQUISITOS TÉCNICOS
- C++17, JUCE (fija la versión) y CMake; VST3 de Windows 64 bits.
- Separa el motor de audio (C++ puro, sin JUCE) de la interfaz y del procesador, para poder probarlo con un programa de prueba normal.
- COMPILACIÓN EN GITHUB: GitHub Actions compila y entrega el .vst3 como artefacto (runner fijo windows-2022, nunca "windows-latest"). Es la forma oficial de compilar: no me pidas instalar herramientas. Después de cada etapa haz commit y push a main, espera el resultado del workflow, léelo y, si falla, explícame la causa y corrígelo antes de pedirme pruebas. Dime exactamente qué run y qué artefacto descargar, y dónde copiarlo (C:\Program Files\Common Files\VST3\, con FL Studio cerrado). Las versiones estables salen con un tag vX.Y.Z (Release).
- Parámetros automatizables (APVTS), con IDs estables y versión; se guardan con el proyecto. Nunca cambiar ni reordenar IDs ni listas de opciones: lo nuevo se agrega al final.
- Hilo de audio: sin reservar memoria, sin bloqueos, sin archivos, sin juce::String.
- Suavizado de parámetros (sin clics), protección contra denormales, sin NaN ni valores infinitos con cualquier entrada.
- Funcionar con 44.1 a 192 kHz, buffers de 1 a 4096 muestras, mono/estéreo según el tipo.
- Si hay oversampling o retardo, informar la latencia al host.
- En la interfaz, llamar a setSize() al FINAL del constructor, cuando ya existen todos los componentes (si no, el programa se cierra al abrir el plugin).
- Si es efecto: bypass limpio, mezcla seco/húmedo, ganancias de entrada y salida.
- Si es instrumento: entrada MIDI, polifonía (con robo de voces), envolventes sin clics al soltar la nota, pitch bend, sustain, y notas colgadas imposibles (All Notes Off).
- Presets: de fábrica y del usuario, y comparación A/B si aplica.

8. FORMA DE TRABAJAR
a) Primero entrega, SIN código: lista de funciones, tabla de parámetros, flujo de señal, estructura de archivos y plan por etapas. Separa lo CONFIRMADO por mis archivos de lo SUPUESTO. Espera mi aprobación.
b) No inventes datos. Si no puedes leer un archivo o falta algo importante, dímelo y pregunta. Haz como máximo 3 preguntas a la vez, las que más cambian el resultado.
c) Implementa una función a la vez, con commits pequeños y claros en español.
d) Tras cada etapa, verifica lo que puedas sin mí: pruebas numéricas del motor (sin NaN, sin continua, ganancias correctas, comportamiento de cada control), que la interfaz se abra y entre completa (captura), y que el CI de GitHub Actions esté en verde.
e) En cada etapa indica: archivos cambiados, resultado del CI, qué artefacto descargar y cómo probar en FL Studio.
f) Nunca digas que algo funciona si no lo probaste. Separa siempre COMPROBADO (con qué prueba) de PENDIENTE. El sonido no lo puedes oír: lo pruebo yo y te cuento.
g) Si hay un error, explica primero la causa y luego corrígelo.
h) Antes de cambios grandes (arquitectura, cambiar IDs, nuevas dependencias), propón un plan corto y espera mi OK.
i) Anota en AGENTS.md lo que quede incierto o sin afinar, para no perderlo.

9. CRITERIO DE TERMINADO
Compila en GitHub Actions (en verde), carga en FL Studio, se ve completo en mi pantalla, produce el resultado esperado, no genera clics, ruidos ni cierres con automatización fuerte, cambios de buffer o de frecuencia de muestreo, y conserva los ajustes (incluido el tamaño de la ventana) al guardar y reabrir el proyecto. Las pruebas de sonido y en FL Studio las haré yo y te diré el resultado.

Empieza por el paso 8a. No escribas código todavía.
