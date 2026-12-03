# FRISAO (FRISAO SIDE + FRISAO TEXTURE)

## Actualizar el plugin en tu Mac (GitHub)
1. En tu repositorio de GitHub: Add file > Upload files.
2. Arrastra la carpeta `Source` (con sus 6 archivos) y `CMakeLists.txt` de este zip. Confirma que reemplazas los archivos.
3. Commit changes.
4. Pestana Actions: espera a que termine la compilacion (circulo verde) y descarga el artefacto.
5. Copia el `.vst3` a /Library/Audio/Plug-Ins/VST3 (reemplaza el anterior) y reescanea en FL Studio.

## Archivos
- Source/PluginProcessor.*  : audio (sidechain, curvas, presets)
- Source/TextureEngine.h    : motor de texturas (granular, glitch, saturacion, crush, filtro, delay)
- Source/PluginEditor.*     : interfaz
- Source/ThinFont.h         : letras finas del titulo


## Cambios: página FRISAO TEXTURE estilo Portal
- Círculo XY con partículas (X = DEEP FX, Y = GRANULATION) + mandos GRANULATION / DEEP FX, REVERSE, TUNING y DRY/WET.
- Granos afinados: solo octavas, quintas y terceras (TUNING), nunca tono aleatorio libre; interpolación cúbica.
- Reverb de 8 líneas con modulación y SHIMMER (octava arriba), eco sincronizado al tempo.
- 10 sonidos (flechas arriba a la derecha). Archivos nuevos: Source/SpaceFx.h (sube la carpeta Source entera).


## Cambios v3
- FRISAO TEXTURE con los colores del sidechain; 4 circulos XY: TRITURAO, LEJOS, BRILLO, SUCIO (doble clic = valor por defecto).
- Botones de encendido (icono power): uno en FRISAO SIDE (sidechain) y otro en FRISAO TEXTURE. Son independientes.
- 10 sonidos con tus nombres; SAVE y GUARDADOS propios para texturas (carpeta ODSTART/Textures), separados de los del sidechain (ODSTART/Presets).


## v0.2 — el plugin se llama FRISAO
- Archivo resultante: FRISAO.vst3 (el proyecto de CMake sigue llamandose ODSTART para no romper tu build.yml).
- Codigo interno nuevo (Fris): FL lo ve como plugin nuevo. Borra el ODSTART.vst3 viejo de /Library/Audio/Plug-Ins/VST3.
- 24 sonidos de textura (reggaeton, dembow, trap, drill, R&B...).

## v0.3 – motor de texturas nuevo
- Cada circulo: el centro = sin efecto, mas lejos = mas efecto (el punto vive dentro del circulo).
- GENERATOR (PAD / AIR / BELLS): convierte la melodia en una textura nueva que sigue sus notas y su ritmo.
- Reverb FDN + shimmer + eco ping-pong limpio, con ducking para que cada cosa tenga su espacio.
- Nivelador + limitador de 2 ms (latencia reportada al host): no satura.
- 24 presets nuevos, muy distintos entre si. El parametro `deepfx` ya no se usa.
