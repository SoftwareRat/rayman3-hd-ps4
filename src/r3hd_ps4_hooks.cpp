// Rayman 3 HD Recompiled — PS4 midasm hooks & HD+ gameplay fixes.
// Implements every midasm hook symbol emitted by config/rexglue/*.toml so the
// recompiled code links cleanly with zero undefined or weak-import symbols.
#include <atomic>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <sched.h>
#include <unistd.h>

#include <rex/logging.h>
#include <rex/ppc/context.h>
#include <rex/runtime.h>
#include <rex/system/kernel_state.h>

// M2 observational hooks (low-overhead on PS4).
void M2ObjectCallA(PPCRegister&, PPCRegister&, PPCRegister&) {}
void M2ObjectCallB(PPCRegister&, PPCRegister&, PPCRegister&) {}
void M2ObjectRead(PPCRegister&, PPCRegister&, PPCRegister&) {}

// M11 GPU wait step: on PS4 Orbis OS, usleep(100) rounds up to a full ~1.04 ms
// kernel tick, which turned 1800-iteration fence polls into 1.835 s freezes!
// Yield cleanly with sched_yield() first so the command-processor core runs
// immediately (~2 us), and only sleep briefly if genuinely stalled > 4096 polls.
void M11GpuWaitStep(PPCRegister&) {
  static std::atomic<unsigned long long> sleeps{0};
  thread_local long long last_ns = 0;
  thread_local unsigned streak = 0;
  timespec ts{};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  const long long now_ns =
      static_cast<long long>(ts.tv_sec) * 1000000000LL + static_cast<long long>(ts.tv_nsec);
  if (now_ns - last_ns > 500000LL) streak = 0;
  last_ns = now_ns;
  ++streak;
  if (streak <= 64) return;
  if (streak <= 4096) {
    sched_yield();
    return;
  }
  usleep(500);
  streak = 0;
  auto n = ++sleeps;
  if ((n & (n - 1)) == 0) REXLOG_INFO("R3HD-PS4: M11 gpu_wait sleeps={}", n);
}

// M18 revisit compatibility hooks (safe default pass-through).
bool M18RevisitRedirect(PPCRegister&) { return false; }
void M18TestWorldEnd(PPCRegister&) {}

// HD+ Sky / Combo hooks (safe default pass-through; can be toggled via PS4 menu later).
void ComboTimedCloseTest(PPCRegister&, PPCRegister&, PPCRegister&, PPCRegister&) {}
void ComboCountdownTest(PPCRegister&) {}
void SkyClearTest(PPCRegister&) {}

// HUD toggle gates (HUD always visible by default on PS4).
void HudScoreGate(PPCRegister&) {}
void HudPlayerHealthGate(PPCRegister&) {}
void HudBossHealthGate(PPCRegister&) {}

// Native high-FPS hooks (PS4 targets locked 60 FPS original cadence).
void Native120StepFloor(PPCRegister&) {}
bool Native120SimGate() { return false; }
bool Native120TimerGate() { return false; }
void Native120PreRender() {}
void Native120PostRender() {}
bool Native120PostGpuGate() { return false; }
bool Native120HudUpdateGate() { return false; }
bool Native120MenuUpdateGate() { return false; }
bool Native120MenuAnimGate() { return false; }
bool Native120InputEdgeGate() { return false; }
void Native120RandSeedProbe(PPCRegister&) {}
void Native120SkelColorPre(PPCRegister&) {}
void Native120SkelShadowPre(PPCRegister&) {}

// 16:10 aspect hook (PS4 outputs standard 16:9 1080p/720p TV).
void Aspect1610ProjectionY(PPCRegister&) {}

// Subtitle background hooks (original presentation).
void SubtitleBgGameplayGate(PPCRegister&) {}
void SubtitleBgGameplayAlpha(PPCRegister&) {}
void SubtitleBgBinkGate(PPCRegister&) {}
void SubtitleBgBinkAlpha(PPCRegister&) {}

// Seamless audio loop hooks (keep original loop parameters when splice is inactive).
void SeamlessFormatLoopBegin(PPCRegister&, PPCRegister&) {}
void SeamlessFormatLoopLength(PPCRegister&, PPCRegister&) {}
void SeamlessFormatLoopCount(PPCRegister& r11) { r11.u64 = 0; }
void SeamlessPlayRegion(PPCRegister&, PPCRegister&, PPCRegister&, PPCRegister&, PPCRegister&,
                        PPCRegister&, PPCRegister&) {}
void SeamlessLoopBegin(PPCRegister&, PPCRegister&, PPCRegister&, PPCRegister&, PPCRegister&) {}
void SeamlessLoopLength(PPCRegister&, PPCRegister&, PPCRegister&, PPCRegister&, PPCRegister&) {}

// PC Settings menu hooks (not injected into Help & Options on PS4).
void SettingsMenuAddEntry() {}
bool SettingsMenuActivate(PPCRegister&) { return false; }
void SettingsMenuHideSave(PPCRegister&, PPCRegister&) {}

// Power-up swirl initializer.
void R3hdSwirlInitialize() {
  REXLOG_INFO("R3HD-PS4: hooks initialized (60 FPS TV mode, Jaguar M11 yield active)");
}
