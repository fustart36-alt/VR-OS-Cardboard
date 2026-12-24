# VR OS 0.2 — Aplicación Android Nativa Real para Google Cardboard

Esta versión reemplaza por completo la prueba 2D anterior por un **motor nativo de Realidad Virtual 3D** escrito en **C++17 + OpenGL ES 2.0 + Kotlin + SDK oficial de Google Cardboard (`googlevr/cardboard` v1.29.0)**.

## Qué incluye esta demostración funcional
1. **SDK oficial de Google Cardboard (`cardboard.h` + `libGfxPluginCardboard.so`)**:
   - `CardboardHeadTracker`: seguimiento real de cabeza 3DOF con fusión de sensores (giroscopio + acelerómetro) y predicción de 50 ms.
   - `CardboardLensDistortion` + `CardboardOpenGlEs2DistortionRenderer`: corrección óptica real de distorsión de barril adaptada a tus lentes mediante perfil Cardboard V1 por defecto o escáner QR oficial (`CardboardQrCode_scanQrCodeAndSaveDeviceParams`).
2. **Renderizado estereoscópico verdadero (2 perspectivas independientes)**:
   - Cada fotograma dibuja la escena 3D dos veces con matrices de cámara y proyección independientes para el ojo izquierdo (`kLeft`) y el ojo derecho (`kRight`) en un Framebuffer Object (FBO).
3. **Habitación virtual 3D de 360 grados**:
   - Sala arquitectónica completa (`10.4 m × 4.5 m × 10.4 m`) con suelo cuadriculado en perspectiva, columnas en las 4 esquinas, iluminación superior y esculturas 3D giratorias alrededor de los 360° para validar el paralaje binocular al girar la cabeza.
4. **Menú virtual flotante en 3D + selección por mirada y controles**:
   - Panel central flotante y ala derecha contextual con tipografía nítida en español generada en texturas OpenGL ES (`VrMenuTextureFactory.kt`).
   - **Puntero por mirada (Gaze Reticle)**: mantener la vista `1.15 s` sobre cualquier botón 3D lo selecciona automáticamente sin tocar la pantalla.
   - **Controles compatibles**: disparador táctil/capacitivo Cardboard, botones de volumen, o mando Bluetooth (`A` / `Enter` = seleccionar, `B` = volver a Inicio, `Y` = centrar cámara).
5. **Ajustes de lentes y separación visual (IPD)**:
   - Escáner de código QR oficial de lentes Cardboard + ajuste fino en vivo de separación interpupilar (`-10 mm` a `+10 mm`) y escala del menú 3D (`75%` a `135%`), guardados en `SharedPreferences`.
6. **Arquitectura modular para futuros juegos y experiencias**:
   - Interfaz C++ `vros::VrExperience` (`core/vr_scene.h`) y registro `VrExperienceRegistry.kt`. Incluye además un botón de prueba de objetivo espacial 3D en *Juegos* para validar la interacción 360°.

## Qué falta (transparencia técnica)
- **Compilación binaria del `.apk` en este chat**: este entorno no dispone de Android SDK/NDK ni compilador ARM, por lo que no puede entregarte el archivo `.apk` compilado directamente aquí.
- **Requisitos físicos del celular**: para seguimiento de cabeza real de 360° con Google Cardboard, el teléfono **debe contar con giroscopio físico** (los celulares sin giroscopio no pueden rotar la cámara suavemente con Cardboard).
- **Seguimiento posicional 6DOF**: Google Cardboard ofrece seguimiento rotacional **3DOF** (mirar en los 360°). Caminar físicamente por la habitación (6DOF) requeriría ARCore o sensores externos.

## Cómo compilar e instalar el APK en tu celular

### Opción 1: Sin computadora (directo desde tu celular con GitHub Actions)
1. Subí o sincronizá este proyecto a un repositorio en **GitHub**.
2. Abrí GitHub desde el navegador de tu teléfono y entrá a la pestaña **Actions**.
3. Ejecutá **Compilar VR OS Cardboard APK**. GitHub instalará automáticamente Android NDK, CMake, clonará `googlevr/cardboard v1.29.0`, compilará el SDK oficial y generará el APK nativo en ~4–6 minutos.
4. Descargá el artefacto **VR-OS-Cardboard-0.2-debug-apk**, descomprimilo e instalá `app-debug.apk` en tu Android.

### Opción 2: En computadora (Linux / macOS / WSL + Android Studio)
1. Ejecutá primero `bash android-vr-os/scripts/build_cardboard_sdk.sh` para compilar `:sdk:assembleRelease` del repositorio oficial de Google Cardboard y copiar `cardboard-sdk.aar`, `cardboard.h` y `libGfxPluginCardboard.so`.
2. Abrí `android-vr-os` en Android Studio (con NDK y CMake 3.22.1 instalados) y ejecutá **Run** en tu celular Android.
