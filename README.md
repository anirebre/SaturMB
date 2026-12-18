# SaturMB

Saturador multibanda en paralelo (VST3, Windows) inspirado en el concepto de Spectre de Wavesfactory.

## Cómo funciona
1. **EQ paralelo de 5 bandas** (shelf grave, 3 campanas, shelf agudo).
2. **Diferencia**: se resta la señal original a la señal ecualizada y solo se procesa lo que el EQ añade.
3. **Saturación por banda**: cada banda usa su propio algoritmo y se suma a la señal seca.

Oversampling elegible para reducir aliasing. Latencia informada al host (compensación automática en FL Studio).

## Algoritmos (17)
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
| Ampli | Preamplificador de guitarra con bocina |
| Transformador | Satura más los graves |
| Foldback | Plegado de onda, muy digital |
| Difuso | Emborrona y estira los transitorios |
| Octava Abajo | Sub-octava más distorsión agresiva |
| Destruir | Bits, reducción de frecuencia de muestreo y recorte |

## Controles
**Gráfico y tabla**: arrastra los puntos blancos (frecuencia y ganancia 0–15 dB). Rueda sobre un punto: Q. Doble clic: reinicia. Tocar un punto o una columna selecciona la banda. En la tabla, clic en Estilo abre el menú y clic en Canal cambia Estéreo/Mid/Side; doble clic en un valor para escribirlo. Detrás de las bandas hay un analizador de espectro de la salida.

**Panel de la banda seleccionada**
- **Drive** (0–36 dB) con compensación automática de nivel.
- **Dinámica**: negativo = gate/expansor, positivo = compresor.
- **Mezcla**: de la diferencia limpia (EQ) a la saturada.
- **Nivel** (-inf a +12 dB).
- **Tone**: Graves (120 Hz), Medios (900 Hz), Agudos (4 kHz) y Presencia (10 kHz), ±12 dB sobre la señal saturada.
- **Solo**: oír solo la saturación de las bandas con solo. **Mute**: la banda no añade nada. **Bypass**: la banda añade solo el EQ limpio, sin saturar.

**Ventana**: abre ajustada a tu pantalla. El selector **Tamaño de ventana** (arriba) la deja en 50 %–125 % sin tener que alcanzar la esquina; también se puede arrastrar la esquina inferior derecha (mantiene la proporción). El tamaño se recuerda por proyecto.

**Globales**: Entrada, Salida, Mezcla y Calidad (oversampling Normal, 2x, 4x u 8x; la latencia se informa al host).

**Presets**: 8 de fábrica, guardar los tuyos (carpeta `%APPDATA%\SaturMB\Presets`) y botón A/B para comparar dos estados.

## Compilar / descargar
La compilación se hace en **GitHub Actions**; no necesitas instalar Visual Studio.
1. Entra en la pestaña **Actions** del repositorio y abre el último run en verde.
2. Descarga el artefacto `SaturMB-VST3-Windows` (zip) y descomprímelo.
3. Cierra FL Studio y copia la carpeta `SaturMB.vst3` a `C:\Program Files\Common Files\VST3\` (no a `Steinberg\VstPlugins`, que es de VST2).
4. En FL Studio: *Options > Manage plugins > Find installed plugins*. Aparece en *Installed > Effects*.

Para publicar una versión descargable: `git tag v1.0.0 && git push --tags` (crea una Release con el zip).

Opcional, compilación local: `cmake -B build -G "Visual Studio 17 2022" -A x64 && cmake --build build --config Release --target SaturMB_VST3`

Si la ventana no cabe en tu pantalla: usa el selector **Tamaño de ventana** (50 %–125 %) de la cabecera.

Licencia: JUCE se usa bajo AGPLv3/comercial; este proyecto debe respetar esa licencia.
