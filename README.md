# Channel Strip 3.0: plugin Audio Unit para Logic Pro

Channel strip profesional con cadena reordenable, hecho en C++ con [JUCE](https://juce.com) 9.
Compila como **Audio Unit** para Logic Pro, GarageBand y MainStage, y también como **VST3** y **app Standalone**. El binario es universal (Apple Silicon + Intel).

![Interfaz](docs/screenshot.png)

```
Entrada ─► PREAMP ─► [ PUERTA · INSERT A · EQ · COMP · TRANSIENT · SAT · INSERT B ] ─► LIMITADOR ─► BASS MONO / WIDTH ─► SALIDA
                      └──────── arrastra para reordenar ────────┘
```

---

## Instalación en tu Mac

### 1. Herramientas (solo la primera vez)
1. **Xcode** desde la App Store. Ábrelo una vez y acepta la licencia.
2. En la Terminal:
   ```bash
   sudo xcode-select -s /Applications/Xcode.app/Contents/Developer
   sudo xcodebuild -license accept
   /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
   # ejecuta los comandos de "Next steps" que muestra Homebrew
   brew install cmake
   ```

### 2. Compilar e instalar
```bash
cd ~/Downloads/ChannelStrip
rm -rf build                       # solo si compilaste una versión anterior
cmake -B build -G Xcode
cmake --build build --config Release
```
El plugin queda instalado en `~/Library/Audio/Plug-Ins/Components/` (AU) y `~/Library/Audio/Plug-Ins/VST3/`.

### 3. Validar y abrir en Logic
```bash
auval -v aufx Chst Mest            # debe terminar en "AU VALIDATION SUCCEEDED"
killall -9 AudioComponentRegistrar
```
En Logic, ve a **Audio FX → Audio Units → MiEstudio → Channel Strip**. Las sesiones de las versiones 1 y 2 se abren con el mismo sonido.

---

## Qué incluye

### Módulos de audio
| Módulo | Funciones |
|---|---|
| **Preamp** | Ganancia ±24 dB con **AUTO −18** (mide 3 s y ajusta la entrada a −18 dBFS RMS), HPF/LPF 12 dB/oct, inversión de fase |
| **Puerta / Expansor** | Umbral, rango, ataque, hold, release, histéresis, filtros HPF/LPF en el detector |
| **EQ de 4 bandas** | Modos **Digital / Analógico / Proporcional**. El analógico iguala la curva del hardware hasta 20 kHz: una campana a 16 kHz se desvía 0,8 dB de la analógica frente a 4 dB del diseño digital clásico. Estéreo / Mid / Side. **EQ dinámico** por banda (de-esser, control de resonancias). Nodos que se arrastran sobre la curva. Analizador de entrada y salida |
| **Compresor** | Modelos **Limpio (VCA) / FET / Opto**, Auto Release, Peak/RMS, mezcla paralela, sidechain externo con HPF y LISTEN, Estéreo / Mid / Side, curva de transferencia e historial de reducción de ganancia |
| **Transient Shaper** | Attack y Sustain ±100 % |
| **Saturador** | Cinta / Válvula / Transistor, nivel compensado, sobremuestreo de 1x a 8x |
| **Limitador True Peak** | Anticipación de 1,5 ms, techo en dBTP, botón **AJUSTAR** a −9 / −14 / −16 / −23 LUFS |
| **Salida** | Bass Mono, anchura estéreo 0–200 %, medidores con pico, RMS y clip, **LUFS M/S/I** (BS.1770) y **correlación de fase** |

### Inserts y macros
- **Inserts A y B** que cargan cualquier **Audio Unit** (menú agrupado por fabricante) o **VST3**, en cualquier punto de la cadena.
- **8 macros automatizables desde Logic**. Cada macro controla parámetros de los plugins cargados (hasta 32 asignaciones por insert). Para asignar: clic derecho en el macro → **Aprender** → mueve el control en la ventana del plugin.
- La latencia de los plugins cargados se compensa, y apagar un insert no la cambia.

### Flujo de trabajo
- **Cadena reordenable:** arrastra los módulos en la barra CADENA. Clic en el punto de cada módulo para encenderlo o apagarlo.
- **Δ Delta:** escuchas solo lo que el plugin añade o quita.
- **Level Match:** el BYPASS suena al mismo volumen que lo procesado, así comparas el sonido y no el nivel.
- **Snapshots A/B/C/D** con copia entre ellos. **Deshacer/Rehacer** ilimitado.
- **Navegador de presets** con búsqueda, categorías y favoritos. Incluye **19 presets de fábrica**, que también aparecen en el menú de presets de Logic.
- **Match EQ** (⚙ → Match EQ): captura una canción de referencia (por sidechain o por la misma pista) y tu pista, y el plugin propone el EQ que acerca el balance tonal.
- **Grupos enlazados** (botón LINK): las instancias del mismo grupo se mueven juntas, con opción de excluir las ganancias. Incluye una vista de todas las instancias de la sesión.
- **Calidad 1x/2x/4x/8x**, **8x automático al exportar**, **Modo Eco** y **medidor de CPU**. La latencia es constante: no cambia al tocar ninguno de estos ajustes.

### Interfaz y personalización
- Escalable del **60 al 200 %**, nítida en Retina. Puedes guardar el tamaño como predeterminado.
- **5 temas:** Oscuro, Grafito, Medianoche, Claro y Alto contraste.
- **Modo de arrastre de las perillas:** vertical, vertical + horizontal o circular.
- Ayudas emergentes (tooltips) en español, que se pueden desactivar.

![Tema claro](docs/tema-claro.png)

### Atajos
| Acción | Atajo |
|---|---|
| Deshacer / Rehacer | Cmd+Z / Cmd+Shift+Z |
| Guardar preset / Guardar como | Cmd+S / Cmd+Shift+S |
| Navegador de presets | Cmd+F |
| Preset anterior / siguiente | ← / → |
| Snapshots A–D | 1 – 4 |
| Bypass · Delta · Level Match | B · D · L |
| Ajuste fino de una perilla | Shift + arrastrar |
| Valor por defecto | Opción-clic o doble clic |
| Escribir un valor | Clic en el número (acepta `2.5k`, `off`) |

---

## Rendimiento (medido)
Con todos los módulos activados, las 4 bandas dinámicas y el limitador True Peak, 10 segundos de audio estéreo a 48 kHz se procesan en:
- **2,6 % de un núcleo** con el saturador a 4x
- **4,0 %** a 8x

Latencia propia: 81 muestras (1,7 ms a 48 kHz).

## Calidad: cómo se ha probado
- **220 pruebas numéricas del DSP** (`Tests/DspTests.cpp`):
  - El medidor LUFS lee −23,0 con la señal de referencia EBU.
  - El limitador nunca supera el techo, y con True Peak la salida queda en −1,07 dBTP medida con reconstrucción 16x.
  - El Match EQ reproduce la curva con un error de 0,2 dB.
- **36 pruebas del plugin completo**:
  - Latencia idéntica en las 4 calidades y con cualquier orden de cadena.
  - Bypass alineado a la muestra.
  - Macros sobre un plugin real cargado en un insert.
  - Grupos enlazados entre dos instancias.
  - Migración de sesiones de la v2.
- **CI incluido** (`.github/workflows/build-macos.yml`): si subes el proyecto a GitHub, cada cambio se compila en un Mac, pasa las pruebas, `auval` y [pluginval](https://github.com/Tracktion/pluginval) (nivel 8), y deja los binarios para descargar.

## Limitaciones
- **Plugins de los inserts:** corren dentro del mismo proceso, así que si uno de ellos se cuelga, se cierra Logic. Aislar cada plugin en un proceso propio exige una app auxiliar firmada y notarizada, que queda fuera de este proyecto.
- **Automatización de los plugins cargados:** se hace mediante los 8 macros, no parámetro a parámetro.
- **Audio Units v3:** los que solo existen como extensión de app no aparecen en el menú de inserts.
- **Level Match:** iguala el nivel del BYPASS, no el de los snapshots entre sí.
- **Grupos enlazados:** copian valores absolutos (no relativos) y solo enlazan instancias dentro de la misma sesión de Logic.

## Estructura del código
```
Source/
├── dsp/            DSP en C++ puro (probado aparte): Biquad (+ diseño analógico), Preamp, Equalizer (dinámico),
│                   Compressor (VCA/FET/Opto), Saturator, Dynamics (puerta, transient), Limiter (True Peak),
│                   Loudness (BS.1770), MatchEq, Utility (M/S, retardo, bass mono, correlación…)
├── host/           Inserts (HostedSlot + macros), nombres de AU, registro de instancias
├── PluginProcessor cadena reordenable, latencia constante, bypass/delta/level match, estado de sesión v3
├── PresetManager   presets de fábrica/usuario, snapshots A–D, favoritos
├── Parameters.h    85 parámetros (IDs estables; los nuevos con versión 2 para Logic)
├── Settings.h      preferencias globales (tema, perillas, tamaño, calidad)
├── PluginEditor    vista escalable, paneles, atajos, menú de ajustes
└── ui/             tema, LookAndFeel, controles, pantallas, cadena, macros, navegador, Match EQ, sesión
```

## Antes de distribuir
- En `CMakeLists.txt` cambia `COMPANY_NAME`, `BUNDLE_ID` y `PLUGIN_MANUFACTURER_CODE`. **No cambies los IDs de `Parameters.h`.**
- **Licencia de JUCE:** AGPLv3 o licencia comercial ([juce.com/get-juce](https://juce.com/get-juce)).
- Para distribuirlo a otros Macs sin avisos: firma con **Developer ID** y **notarización** de Apple.
