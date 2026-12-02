# ODSTART (FRISAO SIDE + FRISAO TEXTURE)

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
