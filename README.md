# Rayman 3 HD Recompiled — PlayStation 4 Port (WIP)

Native PlayStation 4 (Orbis OS / GoldHEN) static recompilation port of **Rayman 3 HD (Xbox 360 XBLA, Title ID `5841123F`)**, built on top of:

- [MysteriousAeon/rayman3-hd-recompiled](https://github.com/MysteriousAeon/rayman3-hd-recompiled) (ReXGlue codegen config & hooks)
- [rexglue-sdk](https://github.com/rexglue/rexglue-sdk) + PS4 Vulkan/Xenos layer (`MP3-PS4` / `rexglue-sdk-nx`)
- [iHaiDeeZ/ps4-kit](https://github.com/iHaiDeeZ/ps4-kit) (OpenOrbis toolchain, Mesa 26.0.8 RADV on GNM with 37 PS4 patches, VideoOut WSI)

> **Legal notice:** This repository contains **no copyrighted game assets, binaries, or recompiled game code**. You must supply your own legally obtained Xbox 360 XBLA files (`Default.xex` + game data) and run `rexglue codegen` yourself.

---

## Current Status (Status Quo)

### What Works on Real PS4 Hardware (`RAYM00003`)
- **Full game logic & 60 FPS execution** (~59.8 FPS steady on PS4 Jaguar cores)
- **48 kHz XAudio2 audio** (music, sound effects, menus)
- **DualShock 4 input** (full menu & in-game navigation)
- **Full 3D Vulkan/RADV rendering into host render targets** (vertex shaders, pixel shaders, DXT1/DXT5 textures, lighting, shadows, depth buffer)
- **Depth & shadow map resolves** (`r001` 1280x720 `kD24S8` = 323,204 unique depth values; `r002` 1024x1024 shadow map = 79,935 unique values)

Proof from direct `vkCmdCopyImageToBuffer` readback of `vulkan_rt.image()` (`VK_FORMAT_R8G8B8A8_UNORM`, 1280x720) on real PS4 hardware (`v01.11`):

![Direct VkImage readback from real PS4 hardware](docs/color_rt_raw.png)

### Key PS4 Port Bugs Already Fixed
1. **Infinite SIGSEGV retry loop on uncommitted guest pages (`v01.03`):**
   - `RexGmQueryProtect` in `src/core/guest_memory_ps4.cpp` returned `REX_GM_WRITE` for uncommitted pages, causing `MMIOHandler::ExceptionCallback` to infinitely retry (~132,000 faults/s). Fixed to return `REX_GM_NONE` when uncommitted.
2. **OpenOrbis `struct stat` `st_size` offset mismatch (`v01.05`):**
   - OpenOrbis `bits/stat.h` uses 32-bit `mode_t`/`nlink_t`, shifting `offsetof(struct stat, st_size)` from **72 to 80** (`st_blocks` in the PS4 FreeBSD 9 kernel), dividing every file size by 512. Fixed in `src/core/filesystem_posix.cpp` with an explicit `OrbisKernelStatLayout` (`static_assert(offsetof(..., st_size) == 72)`).

---

## The One Remaining Bug: Solid Orange/Purple Flickering on Color Resolves

### Exact Symptom & Hardware Evidence
While `vulkan_rt.image()` contains the complete, crisp 3D scene (`docs/color_rt_raw.png`), **every color resolve (`c0_k_8_8_8_8`, 1280x720)** written to `shared_memory_` contains **one single uniform 32-bit value across all 921,600 pixels**, decrementing by exact multiples of **`0x60` (96 bytes)** per resolve (captured via `gpu_debug_resdump=true` in `v01.10`, see [docs/resolves_index.txt](docs/resolves_index.txt) and [docs/census.txt](docs/census.txt)):

| Resolve | Guest Address | Source | Endian | Swap | Result in `shared_memory_` |
|---|---|---|---|---|---|
| `r000` | `0x1EAE1000` | `c0_k_8_8_8_8` | 2 (8-in-32) | 1 | Uniform `0xFFCF8500` (raw LE `0x0085CFFF`) |
| `r001` | `0x1E749000` | `depth_kD24S8` | 2 | 1 | **323,204 unique real 3D depth values** |
| `r002` | `0x1E349000` | `depth_kD24S8` | 2 | 0 | **79,935 unique real shadow map values** |
| `r003` | `0x1EAE1000` | `c0_k_8_8_8_8` (+clear) | 2 | 1 | Uniform `0xFFCF8440` (`-0xC0`) |
| `r004` | `0x17DCF000` | `c0_k_8_8_8_8` | 2 | 1 | Uniform `0xFFCF83E0` (`-0x60`) |
| `r005` | `0x17DCF000` | `c0_k_8_8_8_8` | 2 | 1 | Uniform `0xFFCF8380` (`-0x60`) |
| `r006` | `0x1F6F8000` (frontbuffer) | `c0_k_8_8_8_8` | 0 (none) | 1 | Uniform `0xFFCF8320` (`-0x60`) |

`0xFFCFxxxx` is the low 32 bits of a PS4 GPU virtual address in Mesa RADV's 32-bit VA window (`va32_heap`, `0x44_FFCFxxxx`). Interpreted as `A8R8G8B8`, `R=0xCF, G=0x85, B=0x00` displays as **solid orange**, cycling into **purple/magenta** as the address decrements each frame.

### What Has Already Been Ruled Out
- `sceVideoOut` / swapchain tiling / `VulkanPresenter` / compute vs graphics gamma LUT (`v01.06`–`v01.09`): swapchain RAM matches `shared_memory_` before `IssueSwap`.
- `RADV_PS4_RASTER=0` and `RADV_DEBUG=nofastclears,nodcc,syncshaders` (`v01.08`–`v01.09`): no change.
- `GetDumpPipeline` / `OpImageFetch` on `VK_FORMAT_R8G8B8A8_UNORM` (`v01.13`): replaced with `vkCmdCopyImageToBuffer` -> SSBO -> EDRAM; still uniform solid flickering (color shifted from `0xFFC97400` to `0xFFC83396` due to ~76 KB `va32_heap` shift).
- Mesa 26.0.8 compiled with Clang 23 vs Clang 21 (`v01.15`): rebuilt Mesa 26.0.8 cleanly with **Homebrew `llvm@21` (Clang 21.1.8)** + fresh `/data/R3HD/mesa_cache_c21`; still uniform `0xFFC976DC`.
- `edram_buffer_` + `resolve_fast_32bpp_1x2xmsaa_cs` (`v01.16`): implemented a direct 1-pass `vkCmdCopyImageToBuffer` -> GLSL compute shader (`direct_color_resolve_32bpp_cs`) into `shared_memory_`; still flickering identically.
- `VulkanSharedMemory::GetUsageMasks()` `VK_ACCESS_SHADER_WRITE_BIT` fix from `Gears-of-War-2-PS4` (`v01.17`, stock `render_target_cache.cpp` + Clang 21.1.8 Mesa 26.0.8): still displays solid orange/purple (`frame300.ppm` = uniform `#B679B9`).

---

## Repository Structure

```text
CMakeLists.txt             # PS4 CMake build (links rexglue-sdk + ps4-kit Mesa RADV)
prepare_ps4_tree.py        # Adapts ReXGlue generated C++ for PS4 (REX_PHYS_HOST_OFFSET, unfused FMA)
src/
  main_ps4.cpp             # REX_DEFINE_APP entry point
  r3hd_ps4.cpp             # Early env setup (MESA_SHADER_CACHE_DIR, VSync, heap tag)
  r3hd_ps4_app.h           # R3hdApp (loads game data from /app0/game or /data/R3HD/game)
  r3hd_ps4_hooks.cpp       # Mid-ASM hooks (M11 Jaguar GPU-wait yield, HD+ hook stubs)
sce_sys/icon0.png          # PS4 Home screen icon
patches/
  sdk-r3hd-ps4.patch       # Local patches on top of MP3-PS4 rexglue-sdk
  ps4-kit-macos.patch      # macOS cross-build adaptations for ps4-kit
docs/
  color_rt_raw.png         # Hardware VkImage readback from PS4 (v01.11)
  census.txt               # Frame 300 GPU draw/resolve census (v01.10)
  resolves_index.txt       # Frame 300 resolve dump metadata (v01.10)
```

---

## Credits
- **MysteriousAeon** — [rayman3-hd-recompiled](https://github.com/MysteriousAeon/rayman3-hd-recompiled)
- **iHaiDeeZ (ShiroKlein)** — [ps4-kit](https://github.com/iHaiDeeZ/ps4-kit), `MP3-PS4`, `Vigilante-8-Arcade-PS4`, `Gears-of-War-2-PS4`
- **ReXGlue / Xenia** — static recompilation runtime & Xenos Vulkan GPU backend
