// Rayman 3 HD Recompiled — PS4 ReXApp host.
#pragma once

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/system/gpu_plugin.h>

#if defined(__PS4__)
#include <orbis/SystemService.h>
#include <rex/input/ps4/r3hd_ps4_trophies.h>
#include <ps4_kit.h>
#include <ps4_kit_diag.h>
#include <thread>
#include <unistd.h>
#endif

void R3hdSwirlInitialize();

class R3hdApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<R3hdApp>(new R3hdApp(ctx, "r3hd", PPCImageConfig));
  }

 protected:
  void OnConfigurePaths(rex::PathConfig& paths) override {
    std::error_code ec;
    // Prefer self-contained PKG assets in /app0/game, fall back to /data/R3HD/game.
    const std::filesystem::path app0_game = "/app0/game";
    const std::filesystem::path data_game = "/data/R3HD/game";
    if (std::filesystem::is_regular_file(app0_game / "Default.xex", ec) ||
        std::filesystem::is_regular_file(app0_game / "default.xex", ec)) {
      paths.game_data_root = app0_game;
    } else {
      paths.game_data_root = data_game;
    }
    game_root_ = paths.game_data_root;
    paths.user_data_root = "/data/R3HD/profiles";
    paths.update_data_root = "/data/R3HD/update";
    std::filesystem::create_directories("/data/R3HD/profiles", ec);
    std::filesystem::create_directories("/data/R3HD/logs", ec);
  }

  void OnPreSetup(rex::RuntimeConfig& config) override {
    if (config.gpu_plugin.empty()) {
      config.gpu_plugin = "xenos";
    }
    // Run full XBLA title (bit 0 of license_mask) instead of trial mode.
    if (!rex::cvar::HasNonDefaultValue("license_mask")) {
      rex::cvar::SetFlagByName("license_mask", "1");
    }
    if (!rex::cvar::HasNonDefaultValue("gpu_allow_invalid_fetch_constants")) {
      rex::cvar::SetFlagByName("gpu_allow_invalid_fetch_constants", "true");
    }
    // Enable native DualShock 4 vibration (and reactive lightbar LED).
    if (!rex::cvar::HasNonDefaultValue("input_vibracion")) {
      rex::cvar::SetFlagByName("input_vibracion", "true");
    }
    // Enable native PS4 Trophy unlock toast notifications.
    if (!rex::cvar::HasNonDefaultValue("logros_aviso_en_pantalla")) {
      rex::cvar::SetFlagByName("logros_aviso_en_pantalla", "true");
    }
#if defined(__PS4__)
    // Match the PS4 system language automatically, falling back to English (1).
    if (!rex::cvar::HasNonDefaultValue("user_language")) {
      int32_t ps4_lang = -1;
      uint32_t xlang = 1;  // XLanguage::kEnglish
      if (sceSystemServiceParamGetInt(ORBIS_SYSTEM_SERVICE_PARAM_ID_LANG, &ps4_lang) == 0) {
        switch (ps4_lang) {
          case ORBIS_SYSTEM_PARAM_LANG_JAPANESE:      xlang = 2;  break;
          case ORBIS_SYSTEM_PARAM_LANG_GERMAN:        xlang = 3;  break;
          case ORBIS_SYSTEM_PARAM_LANG_FRENCH:
          case ORBIS_SYSTEM_PARAM_LANG_FRENCH_CA:     xlang = 4;  break;
          case ORBIS_SYSTEM_PARAM_LANG_SPANISH:
          case ORBIS_SYSTEM_PARAM_LANG_SPANISH_LA:    xlang = 5;  break;
          case ORBIS_SYSTEM_PARAM_LANG_ITALIAN:       xlang = 6;  break;
          case ORBIS_SYSTEM_PARAM_LANG_KOREAN:        xlang = 7;  break;
          case ORBIS_SYSTEM_PARAM_LANG_CHINESE_T:     xlang = 8;  break;
          case ORBIS_SYSTEM_PARAM_LANG_PORTUGUESE_PT:
          case ORBIS_SYSTEM_PARAM_LANG_PORTUGUESE_BR: xlang = 9;  break;
          case ORBIS_SYSTEM_PARAM_LANG_CHINESE_S:     xlang = 10; break;
          case ORBIS_SYSTEM_PARAM_LANG_POLISH:        xlang = 11; break;
          case ORBIS_SYSTEM_PARAM_LANG_RUSSIAN:       xlang = 12; break;
          default:                                    xlang = 1;  break;  // English fallback
        }
      }
      rex::cvar::SetFlagByName("user_language", std::to_string(xlang));
      rex::r3hd_ps4_trophies::SetGerman(xlang == 3);
    }
#endif
  }

  void OnPostInitLogging() override {
    REXLOG_INFO("R3HD-PS4: Rayman 3 HD Recompiled (PS4 Orbis / Mesa RADV / Jaguar)");
    R3hdSwirlInitialize();
  }

  void OnLoadXexImage(std::string& xex_image) override {
    std::error_code ec;
    if (std::filesystem::is_regular_file(game_root_ / "Default.xex", ec)) {
      xex_image = "game:\\Default.xex";
    } else {
      xex_image = "game:\\default.xex";
    }
    REXLOG_INFO("R3HD-PS4: loading XEX {} from {}", xex_image, game_root_.string());
  }

 private:
  std::filesystem::path game_root_ = "/app0/game";

 protected:

  void OnPostLoadXexImage() override {
    REXLOG_INFO("R3HD-PS4: Default.xex loaded (entry=820E13F8)");
  }

  void OnPostSetup() override {
    REXLOG_INFO("R3HD-PS4: runtime initialized (RADV_PS4_RASTER={})",
                std::getenv("RADV_PS4_RASTER") ? std::getenv("RADV_PS4_RASTER") : "unset");
  }
};
