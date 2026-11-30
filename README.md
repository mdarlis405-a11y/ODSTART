# ODSTART

## Opcion A: compilar en tu ordenador
Requisitos: CMake 3.22+, compilador C++17 (Xcode / Visual Studio) e internet.

    cmake -B build
    cmake --build build --config Release

El plugin queda en build/ODSTART_artefacts/.

## Opcion B: compilar automaticamente en GitHub (sin instalar nada)
1. Crea un repositorio en github.com y sube todo el contenido de esta carpeta
   (incluida la carpeta oculta .github).
2. Ve a la pestana "Actions" y espera a que termine "Compilar ODSTART".
3. Entra en la ejecucion y descarga "ODSTART-windows-latest" o "ODSTART-macos-latest".
4. Copia el .vst3 a:
   - Windows: C:\Program Files\Common Files\VST3
   - Mac: /Library/Audio/Plug-Ins/VST3 (y .component en /Library/Audio/Plug-Ins/Components)
