// pacificrim - mid-asm hook bodies.
//
// PacificRimSwapHook fires on the guest thread at the single VdSwap call site
// (bl at 0x823D74D0, inside sub_823D7148's present path), once per presented
// frame. With the built-in GPU service nothing waits for a vertical blank, so
// the game would run as fast as the host allows (100+ Hz measured,
// 2026-10-17); the cap paces it like Real Steel's realsteel_guest_fps_cap.
//
// Frame-rate modes (2026-10-17). The game logic steps once per frame, scaled
// by the engine's frame-rate block at 0x82687920 (Yuke's engine, shared with
// Real Steel): +8 fps, +28 1/fps, +32 fps (float), +36 ms (float), +40 ms
// (int), +60 / +64 speed scales (60/fps, fps/60). sub_8230AA80(fps) sets 25,
// 30, 50 or 60; sub_8230AC20 / sub_8230ACC0 drop to 30 / raise to 60 around
// some game states. The engine's own mode is 60 (the default here); 30 is the
// engine's 30 mode; 120 extends the same pattern. pr_frame_rate picks the
// mode, the game's own switches are overridden, and the frame cap follows.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>
#include <unordered_map>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <rex/cvar.h>
#include <rex/logging.h>

#include "generated/default/pacificrim_init.h"

REXCVAR_DEFINE_INT32(pr_frame_rate, 60, "Pacific Rim",
                     "Frame rate: 30, 60 or 120 (the game runs at normal speed "
                     "in each; 60 is the engine's own mode)")
    .range(30, 120)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_DOUBLE(pr_fps_cap_override, 0.0, "Pacific Rim",
                      "Frame cap override (0 = follow pr_frame_rate; another "
                      "value changes the game speed: slow motion / fast "
                      "forward, profiling)")
    .range(0.0, 480.0)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

namespace {
using clock = std::chrono::steady_clock;

// --- frame-rate mode ---------------------------------------------------------
constexpr uint32_t kFrameBlock = 0x82687920;
uint8_t* g_base = nullptr;   // guest memory, from the first hooked call
int g_applied_fps = 0;

int FrameRate() {
  const int f = REXCVAR_GET(pr_frame_rate);
  return f >= 90 ? 120 : f >= 45 ? 60 : 30;
}
void StoreBE32(uint8_t* base, uint32_t addr, uint32_t v) {
  uint8_t* p = base + addr;
  p[0] = uint8_t(v >> 24);
  p[1] = uint8_t(v >> 16);
  p[2] = uint8_t(v >> 8);
  p[3] = uint8_t(v);
}
uint32_t Bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
void ApplyFrameRate(uint8_t* base) {
  if (base == nullptr) return;
  const int fps = FrameRate();
  const float scale = 60.0f / float(fps);
  StoreBE32(base, kFrameBlock + 8, uint32_t(fps));
  StoreBE32(base, kFrameBlock + 28, Bits(1.0f / float(fps)));
  StoreBE32(base, kFrameBlock + 32, Bits(float(fps)));
  StoreBE32(base, kFrameBlock + 36, Bits(1000.0f / float(fps)));
  StoreBE32(base, kFrameBlock + 40, uint32_t(1000 / fps));
  StoreBE32(base, kFrameBlock + 60, Bits(scale));
  StoreBE32(base, kFrameBlock + 64, Bits(1.0f / scale));
  if (fps != g_applied_fps) {
    g_applied_fps = fps;
    REXLOG_INFO("[framerate] engine frame-rate mode {} fps", fps);
  }
}

clock::time_point g_next_swap;
bool g_primed = false;
clock::time_point g_win_start;
clock::time_point g_last_swap;
uint64_t g_win_swaps = 0;
uint64_t g_total_swaps = 0;
std::vector<float> g_intervals_ms;

// One sleep for the bulk, a spin for the last 1 ms (as in Real Steel).
void WaitUntil(clock::time_point deadline) {
  const auto wake = deadline - std::chrono::microseconds(1000);
#ifdef _WIN32
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
  thread_local HANDLE timer = CreateWaitableTimerExW(
      nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
  const auto remaining = wake - clock::now();
  if (remaining > clock::duration::zero()) {
    LARGE_INTEGER due;
    due.QuadPart = -std::max<long long>(
        1, std::chrono::duration_cast<std::chrono::nanoseconds>(remaining).count() / 100);
    if (timer != nullptr && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
      WaitForSingleObject(timer, INFINITE);
    } else {
      while (clock::now() < wake) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }
#else
  if (wake > clock::now()) std::this_thread::sleep_until(wake);
#endif
  while (clock::now() < deadline) std::this_thread::yield();
}
}  // namespace

void PacificRimSwapHook() {
  const clock::time_point now = clock::now();
  if (g_base != nullptr && FrameRate() != g_applied_fps) ApplyFrameRate(g_base);
  const double override_cap = REXCVAR_GET(pr_fps_cap_override);
  const double cap = override_cap > 0.0 ? override_cap : double(FrameRate());
  if (g_win_start.time_since_epoch().count() == 0) g_win_start = now;
  if (cap >= 1.0) {
    const auto period = std::chrono::duration_cast<clock::duration>(
        std::chrono::duration<double>(1.0 / cap));
    if (!g_primed) {
      g_primed = true;
      g_next_swap = now + period;
    } else if (now > g_next_swap + period * 2) {
      g_next_swap = now + period;  // a real stall: no catch-up burst
    } else {
      WaitUntil(g_next_swap);
      g_next_swap += period;
    }
  } else {
    g_primed = false;
  }
  const clock::time_point released = clock::now();
  if (g_last_swap.time_since_epoch().count() != 0) {
    g_intervals_ms.push_back(
        float(std::chrono::duration<double, std::milli>(released - g_last_swap).count()));
  }
  g_last_swap = released;
  ++g_win_swaps;
  ++g_total_swaps;
  const double elapsed_s = std::chrono::duration<double>(released - g_win_start).count();
  if (elapsed_s >= 5.0) {
    std::vector<float> v = g_intervals_ms;
    std::sort(v.begin(), v.end());
    REXLOG_INFO("[tickrate] guest swap rate {:.2f} Hz (cap {:.1f}); interval ms p50 {:.2f} "
                "max {:.2f} (total {})",
                double(g_win_swaps) / elapsed_s, cap, v.empty() ? 0.0f : v[v.size() / 2],
                v.empty() ? 0.0f : v.back(), g_total_swaps);
    g_intervals_ms.clear();
    g_win_start = released;
    g_win_swaps = 0;
  }
}

// The engine's frame-rate setup (init: sets the block from its config, then
// calls sub_8230AA80): afterwards the chosen mode.
extern "C" REX_FUNC(sub_8230ABC8) {
  __imp__sub_8230ABC8(ctx, base);
  g_base = base;
  ApplyFrameRate(base);
}
// SetFrameRate(fps): any request ends in the chosen mode.
extern "C" REX_FUNC(sub_8230AA80) {
  __imp__sub_8230AA80(ctx, base);
  g_base = base;
  ApplyFrameRate(base);
}
// The game's own drop-to-30 / raise-to-60 around some states: the chosen mode.
extern "C" REX_FUNC(sub_8230AC20) {
  g_base = base;
  ApplyFrameRate(base);
}
extern "C" REX_FUNC(sub_8230ACC0) {
  g_base = base;
  ApplyFrameRate(base);
}

// Colour animation tracks ("COML" blocks; sub_8257CE70(block, track)) advance
// an integer counter by 60 / fps (integer division of the frame-rate block's
// +8): 1 per call in the engine's 60 mode, 2 in its 30 mode - and 0 in the
// 120 mode, so a track never moved: the title's sky and carrier lights stayed
// black (2026-10-18; first taken for a Windows-only bug because only the
// Windows test profile was set to 120). The update is not per frame - a
// track is started with one call (limit 1: the end-of-track path then
// computes its colour) - so the 120 mode steps every other CALL of a track,
// the first one included: one unit per two calls, the mode's speed.
extern "C" REX_FUNC(sub_8257CE70) {
  if (g_applied_fps != 120 || base == nullptr) {
    __imp__sub_8257CE70(ctx, base);
    return;
  }
  static std::unordered_map<uint64_t, bool> phase;  // (block, track) -> step on this call
  const uint64_t key = (uint64_t(ctx.r3.u32) << 32) | ctx.r4.u32;
  auto it = phase.find(key);
  const bool step = it == phase.end() ? true : it->second;
  phase[key] = !step;
  if (!step) {
    __imp__sub_8257CE70(ctx, base);
    return;
  }
  StoreBE32(base, kFrameBlock + 8, 60);
  __imp__sub_8257CE70(ctx, base);
  StoreBE32(base, kFrameBlock + 8, 120);
}
