# SaturMB

Saturador multibanda en paralelo (VST3, Windows) inspirado en el concepto de Spectre de Wavesfactory.

## Cómo funciona
1. **EQ paralelo de 5 bandas** (shelf grave, 3 campanas, shelf agudo).
2. **Diferencia**: se resta la señal original a la señal ecualizada y solo se procesa lo que el EQ añade.
3. **Saturación por banda**: cada banda usa su propio algoritmo y se suma a la señal seca.

Procesa a 2x de sobremuestreo para reducir aliasing. Latencia informada al host (compensación automática en FL Studio).

## Algoritmos
| Nombre | Descripción |
|---|---|
| Limpio | EQ paralelo natural, sin saturación |
| Tubo | Válvula, asimétrica y suave |
| Cálido | Válvula cálida, armónicos pares suaves |
| Duro | Transistor / soft-clip cúbico |
| Cinta | Cinta, redondeada y con agudos suavizados |
| Diodo | Recorte asimétrico de diodo |
| Cruce | Clase B, distorsión de cruce |
| Bits | Reducción de bits |
| Recorte | Clipping digital duro |
| Onda Completa | Rectificación de onda completa |
| Media Onda | Rectificación de media onda |

## Controles
- Arrastra los puntos blancos: frecuencia (horizontal) y ganancia (vertical, 0–15 dB). Rueda sobre un punto: Q. Doble clic: reinicia.
- Tabla: frecuencia, ganancia, Q, algoritmo (clic = menú) y canal (Estéreo / Mid / Side, clic = cambia). Doble clic en un valor para escribirlo.
- Entrada, Salida y Mezcla (cantidad de saturación añadida).

## Compilar / descargar
Cada push a `main` compila en GitHub Actions: pestaña **Actions** → último run → artefacto `SaturMB-VST3-Windows`.
Para publicar una release: `git tag v1.0.0 && git push --tags`.

Instalación: copia la carpeta `SaturMB.vst3` a `C:\Program Files\Common Files\VST3\` y reescanea plugins en FL Studio.

Compilación local: `cmake -B build -G "Visual Studio 17 2022" -A x64 && cmake --build build --config Release --target SaturMB_VST3`

Licencia: JUCE se usa bajo AGPLv3/comercial; este proyecto debe respetar esa licencia.
