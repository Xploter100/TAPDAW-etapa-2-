# TAPDAW
**DAW creado por TAPELAB.** Código e interfaz propios, escritos desde cero en C++ con [JUCE](https://juce.com).

## Qué incluye (versión 0.2)
- **Pantalla de inicio:** el disco de vinilo (logo) gira rápido a la derecha y luego despacio a la izquierda, en bucle, mientras carga.
- **Ventana adaptada a la pantalla:** nunca sobrepasa el área visible, así que cerrar / maximizar / minimizar siempre se alcanzan.
- **Estilo oscuro con blanco como color principal:** clips de colores planos con su onda, cabeceras de pista de color con número y volumen en dB.
- **Playlist** de 8 pistas con clips de audio y clips de patrón. Doble clic en un carril vacío crea un patrón.
- **Piano roll:** crea, mueve, alarga y borra notas; rejilla 1/4 a 1/32; teclado que suena; zoom y desplazamiento.
- **Sintetizador integrado** (seno, sierra, cuadrada, triangular; ataque, caída, sostén, relajación, filtro, resonancia) y **batería sintética** (bombo, caja, hi-hats, palmas, toms, rim). No usan samples, casi no ocupan RAM.
- **Secuenciador de pasos:** 8 sonidos de batería × 16 pasos por compás; arrastra para pintar pasos.
- **Mezclador:** 8 canales + master con fader, panorama, mute, solo, medidores y **4 efectos por canal**:
  Filtro, Ecualizador de 3 bandas, Compresor, Distorsión, Delay (sincronizado al tempo), Reverb y Chorus.
- **Explorador de samples** con buscador: un clic previsualiza; arrastra a la playlist para crear un clip.
- Proyectos `.tapdaw` (guardan patrones, notas, instrumentos, efectos y mezcla), selector de dispositivo de audio.
- Formatos de audio: WAV, AIFF, FLAC, OGG y MP3.

## Atajos
Espacio = reproducir / pausa · Supr = borrar clip · Rueda = desplazar · Ctrl + rueda = zoom ·
Mayús + rueda (piano roll) = mover en el tiempo · Clic derecho = menú / borrar nota ·
En el mezclador: clic en una ranura «+» para elegir efecto; clic derecho en una ranura para cambiarlo.

## Poca RAM por diseño
- Samples en 16 bits estéreo compartidos entre clips; el explorador solo carga un sample al previsualizar.
- Los instrumentos y la batería se generan en tiempo real (sin samples).
- El hilo de audio no reserva memoria ni usa cerrojos.
- Medidor «Samples en RAM» en el explorador.

## Compilar con GitHub
1. Sube esta carpeta a un repositorio de GitHub.
2. En **Actions**, el workflow *Build TAPDAW* compila con MSVC + Ninja, prueba el motor de audio y crea:
   - `TAPDAW-Setup` → el **instalador** (`TAPDAW-Setup.exe`): pregunta en qué carpeta instalar.
   - `TAPDAW-portable` → `TAPDAW.exe` suelto.

## Pruebas del motor de audio
`tests/test_core.cpp` prueba efectos, instrumentos y mezcla sin necesitar JUCE:
`g++ -std=c++17 -O1 -fsanitize=address,undefined -ISource/Core tests/test_core.cpp -o test_core && ./test_core`

## Estructura
```
Source/Core/        motor de audio sin JUCE (Dsp, Effects, Instrument, EngineCore)
Source/Main.cpp     arranque, pantalla de inicio y ventana
Source/MainComponent.h   une todo; guardar/abrir proyecto
Source/Engine.h     une el núcleo con el dispositivo de audio de JUCE
Source/PlaylistView.h  PianoRollView.h  StepSeqView.h  MixerView.h  BrowserPanel.h  TransportBar.h
Source/VinylLogo.h  logo (disco de vinilo)      Source/Theme.h  colores y estilo
installer/TAPDAW.iss    instalador (Inno Setup)
```

## Pendiente para próximas etapas
Velocidad (velocity) de notas en el piano roll, plugins VST3, exportar a WAV, streaming de samples largos
desde disco, recorte de clips de audio y más efectos.
