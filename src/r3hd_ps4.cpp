// Rayman 3 HD Recompiled — PS4 runtime configuration for ps4-kit.
#include <cstdlib>
#include <sys/stat.h>

#include <ps4_kit.h>
#include <ps4_kit_diag.h>
#include <ps4_vk_wsi.h>

PS4_DIAG_DATA_DIR("/data/R3HD");

__attribute__((constructor(101))) static void r3hd_ps4_early_env() {
  mkdir("/data/R3HD", 0777);
  mkdir("/data/R3HD/mesa_cache_c21", 0777);
  setenv("MESA_SHADER_CACHE_DIR", "/data/R3HD/mesa_cache_c21", 1);
  ps4kit::set_force_vsync(true);
}

extern "C" void ps4_kit_configure_heap(ps4_kit_heap_options* options) {
  options->log_tag = "r3hd";
  options->source_order = PS4_KIT_HEAP_DIRECT_FIRST;
}
