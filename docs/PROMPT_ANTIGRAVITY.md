# Prompt para empezar en Antigravity

Abre la carpeta del proyecto (clonada de https://github.com/anirebre/SaturMB) como workspace y pega esto en el chat del agente:

---

Eres mi ingeniero de audio y C++. Este repositorio es SaturMB, un plugin VST3 para Windows hecho con JUCE 8 y CMake, que uso en FL Studio. Lee primero `AGENTS.md` (reglas, arquitectura, flujo de senal, como compilar, checklist y lista de pendientes) y `README.md`.

Quiero seguir desarrollandolo contigo. Esta sesion:

1. Confirma que entendiste el proyecto resumiendome en 5 lineas como funciona el motor (EQ paralelo -> diferencia -> saturacion por banda).
2. Revisa que compile: ejecuta la prueba `Tests/dsp_test.cpp` y dime el resultado. Si tengo Visual Studio 2022 y CMake instalados, compila tambien el plugin completo; si no, dime que me falta instalar o usamos GitHub Actions.
3. Luego propon un plan corto para esta mejora y espera mi aprobacion antes de programar: **[ESCRIBE AQUI LO QUE QUIERES, por ejemplo: "agregar Feedback por banda" o "mejorar el sonido del estilo Ampli"]**.

Reglas: respeta `AGENTS.md` (no cambies IDs de parametros ni el orden de los estilos, no copies codigo de FabFilter, nada de memoria dinamica en el hilo de audio). Explicame los cambios en lenguaje sencillo, y cuando termines dime claramente que no pudiste probar el sonido para que yo lo pruebe en FL Studio. Haz commits pequenos y claros en espanol.

---

## Que necesita tener instalado (Windows)
- Git
- Visual Studio 2022 Community con la carga de trabajo "Desarrollo de escritorio con C++" (o "Build Tools 2022")
- CMake 3.22 o superior
- (Opcional) Si no quiere instalar Visual Studio, puede programar con el agente y compilar solo con GitHub Actions (pestana Actions del repositorio).

## Comandos utiles
```
git clone https://github.com/anirebre/SaturMB.git
cd SaturMB
g++ -std=c++17 -O2 -Wall -ISource Tests/dsp_test.cpp -o dsp_test && ./dsp_test
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target SaturMB_VST3 --parallel
```
