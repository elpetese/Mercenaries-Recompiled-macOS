# Port a macOS (Apple Silicon) + Metal nativo usando `apexJCL/xboxrecomp`

Este documento recoge la comparación exacta entre el runtime incluido en `Mercenaries-Recompiled/src` y [`apexJCL/xboxrecomp`](https://github.com/apexJCL/xboxrecomp) (usado por `automodellista-recomp`), junto con las adaptaciones ya aplicadas y los pasos restantes para compilar y depurar en un Mac real.

## 1. Comparación `Mercenaries-Recompiled/src` vs `apexJCL/xboxrecomp/src`

| Subsistema | `apexJCL/xboxrecomp` (ya listo para macOS) | Exclusivo / modificado en `Mercenaries-Recompiled` | Acción requerida |
|---|---|---|---|
| **Gráficos / Metal** | `nv2a_pb_metal.m`, `metal_compile.m`, `d3d8_combiners_msl.c`, `d3d8_vsh_msl.c`, `pb_backend.c/.h`, `d3d11_host_sdl.c` | `nv2a_pgraph_d3d11.c` (12k líneas), `d3d8_scaled_lines.c`, `d3d8_triangle_depth.c`, `d3d8_frame_timing.h`, `d3d8_shader_cache.c`, `d3d8_compiler.c` | Mapear las APIs de `main.c` y `recomp_manual.c` a `pb_backend` / `nv2a_pb_metal.m` y portar los casos especiales de *Mercenaries* (p. ej. *authentic haze*, *scaled lines*, *triangle depth*). |
| **Plataforma / MMIO** | `mmio_decode_a64.h` (ARM64), `win32_compat.c` con soporte macOS/Apple Silicon | `win32_compat.c` (solo Linux) | Usar `apexJCL/xboxrecomp/src/platform` directamente; en `ports/mercenaries/src` usar `platform_compat.h`. |
| **Audio / APU** | `apu_sdl.c` (SDL audio), `apu_dsp_emu.c` (DSP en C sin `.lib` MSVC) | `apu_xaudio2.c` (stubs en POSIX), `third_party/dsp56300/msvc-x64-v0.1.3` | Usar `apu_sdl.c` y `apu_dsp_emu.c` de `apexJCL/xboxrecomp`. |
| **Kernel** | `kernel_*` portables + `OpenSSL::Crypto` | `preview_log.c/.h`, `mod_overlay.c/.h`, `file_observer.h` | `platform_compat.h` provee *stubs* para `xbox_preview_log_*` cuando `MERCENARIES_APEX_BACKEND=1`. |
| **Input** | `input_core.c`, `keyboard_sdl.c`, `joy_virtual_sdl.c`, `ffb_sdl.c` | `xinput_device.c`, `dualsense_sdl.c` | Usar `apexJCL/xboxrecomp/src/input` (SDL) y adaptar `recomp_controls.c`. |

## 2. Adaptaciones ya aplicadas en esta rama (`macos-metal-port`)

- `ports/mercenaries/CMakeLists.txt`:
  - Habilita `OBJC` en `APPLE` y `-ffp-contract=off` en Clang/GNU (paridad exacta de coma flotante en ARM64).
  - Detecta `nv2a_pb_metal.m` en `XBOXRECOMP_DIR` y define `MERCENARIES_APEX_BACKEND=1`.
  - Mueve librerías Win32 (`d3d11`, `dxgi`, `dxguid`, `xinput`, `winmm`) y `mercenaries_launcher` bajo `if(WIN32)`.
  - Usa `plugin_host_posix.c` en `NOT WIN32` y enlaza `Metal`, `QuartzCore`, `Cocoa`, `AudioToolbox`, `CoreFoundation`, `IOKit` en `APPLE`.
- `ports/mercenaries/src/platform_compat.h`:
  - Capa POSIX/macOS para `MAX_PATH`, `strcpy_s`, `strcat_s`, `_snprintf_s`, `GetEnvironmentVariableA`, `SetEnvironmentVariableA`, `GetModuleFileNameA` (`_NSGetExecutablePath`), `__declspec(thread)`, `VK_*` / `MapVirtualKeyW`, parser/writer `.ini` (`GetPrivateProfile*` / `WritePrivateProfileStringA`) y *stubs* para `MERCENARIES_APEX_BACKEND`.
- Todos los archivos de `GAME_SOURCES` (`main.c`, `recomp_manual.c`, `recomp_controls.c`, `recomp_prompts.c`, `recomp_options.c`, `mod_compatibility.c`, `mod_saves.cpp`, `ps2_upgrades.c`, `dev_menu.c`, `dev_overlay.c`, `dev_missions.c`, `free_cam.c`, `plugin_host_posix.c`, etc.) han pasado verificación de sintaxis (`gcc`/`g++ -fsyntax-only`) contra `apexJCL/xboxrecomp`.
- Scripts macOS:
  - `ports/mercenaries/scripts/recompile-macos.sh`
  - `ports/mercenaries/scripts/build-macos.sh`

## 3. Siguientes pasos en tu Mac real (Apple Silicon + Metal)

Al compilar y depurar en macOS con tu ISO retail USA de *Mercenaries*:

1. **Presentación y ventana SDL/Metal**:
   - Conectar los stubs de `d3d8_SetFrameCap`, `d3d8_SetVSync`, `d3d8_ResizePresentation` y `d3d8_ServiceDisplayRefresh` de `platform_compat.h` al bucle de ventana/presentación de `apexJCL/xboxrecomp` (`nv2a_pb_metal.m`).
2. **Controles y prompts en macOS**:
   - Conectar `recomp_controls.c` (`#else`) a `SDL_GetKeyboardState` / `SDL_GetRelativeMouseState` y `recomp_prompts.c` (`pgraph_d3d11_register_ui_texture`) a Metal.
3. **Ajustes gráficos específicos de *Mercenaries* en `nv2a_pb_metal.m`**:
   - Portar los casos particulares que necesite el juego (p. ej. *authentic haze*, `d3d8_scaled_lines`, `d3d8_triangle_depth`) usando **Xcode Metal Frame Capture**.
4. **Plugins (opcional)**:
   - Si en el futuro se soportan `.dylib` de plugins en macOS, implementar `accessible()` con `mach_vm_region` en `plugin_host.cpp`.

## 4. Cómo ejecutar en tu Mac (Apple Silicon)

```bash
brew install cmake ninja python@3.12 sdl3 openssl@3
# 1. Extraer tu ISO retail USA en game_files/mercenaries-retail/
# 2. Generar los archivos C recompilados:
./ports/mercenaries/scripts/recompile-macos.sh ./game_files/mercenaries-retail
# 3. Configurar y compilar con apexJCL/xboxrecomp:
./ports/mercenaries/scripts/build-macos.sh
```
