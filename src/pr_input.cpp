// pacificrim - scripted pad input for unattended testing (from Real Steel's
// realsteel_native_render.cpp). --pr_input_live names a text file holding
// "<sequence number> <buttons>": every new sequence number is one tap of the
// buttons (held 6 frames, "NAME@90" holds 90), names joined by '+': A B X Y
// START BACK UP DOWN LEFT RIGHT LB RB L3 R3, LSUP LSDOWN LSLEFT LSRIGHT
// (left stick), LT RT. --pr_input_live2 is the same for pad 1 (player 2).
// While a file is given that pad reads as a connected standard gamepad.
//
// The game's XInput wrappers: GetState sub_823B9EC0 (user r3, state r4),
// GetCapabilities sub_823B9EB8 (user r3, flags r4, caps r5), GetKeystroke
// sub_823B9F98 (user r3, flags r4, keystroke r5).
#include "generated/default/pacificrim_init.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>

REXCVAR_DEFINE_STRING(pr_input_live, "", "Pacific Rim",
                      "Text file holding the pad buttons to press now (testing)");
REXCVAR_DEFINE_STRING(pr_input_live2, "", "Pacific Rim",
                      "Like pr_input_live, for pad 1 (player 2)");

namespace {

// a 60 Hz frame clock (the stock renderer gives no frame count of its own)
uint64_t Frame() {
  static const auto start = std::chrono::steady_clock::now();
  return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() * 60 / 1000);
}

uint16_t ParseButtons(char* names) {
  static const struct { const char* name; uint16_t bit; } kNames[] = {
      {"UP", 0x0001}, {"DOWN", 0x0002}, {"LEFT", 0x0004}, {"RIGHT", 0x0008},
      {"START", 0x0010}, {"BACK", 0x0020}, {"L3", 0x0040}, {"R3", 0x0080},
      {"LB", 0x0100}, {"RB", 0x0200}, {"A", 0x1000}, {"B", 0x2000},
      {"X", 0x4000}, {"Y", 0x8000}};
  uint16_t buttons = 0;
  for (char* tok = std::strtok(names, "+ \r\n"); tok != nullptr; tok = std::strtok(nullptr, "+ \r\n"))
    for (const auto& n : kNames)
      if (std::strcmp(tok, n.name) == 0) buttons |= n.bit;
  return buttons;
}

bool LiveActive(uint32_t pad) {
  static const bool active[2] = {!REXCVAR_GET(pr_input_live).empty(), !REXCVAR_GET(pr_input_live2).empty()};
  return pad < 2 && active[pad];
}

struct Analog {
  int16_t lx = 0, ly = 0;
  uint8_t lt = 0, rt = 0;
};

struct Pad {
  uint64_t read_frame = ~0ull, hold_until = 0;
  unsigned long long last_seq = 0;
  uint16_t buttons = 0;
  Analog analog;
};
Pad g_pads[2];
std::mutex g_mutex;

// buttons and analog of a pad now
uint16_t Live(uint32_t pad, uint64_t frame, Analog* analog) {
  if (pad > 1 || !LiveActive(pad)) return 0;
  std::lock_guard<std::mutex> lock(g_mutex);
  Pad& p = g_pads[pad];
  if (frame != p.read_frame) {
    p.read_frame = frame;
    static const std::string paths[2] = {REXCVAR_GET(pr_input_live), REXCVAR_GET(pr_input_live2)};
    if (FILE* f = std::fopen(paths[pad].c_str(), "r")) {
      char line[128] = {};
      unsigned long long seq = 0;
      char names[100] = {};
      if (std::fgets(line, sizeof(line), f) != nullptr && std::sscanf(line, "%llu %99s", &seq, names) >= 1 && seq != p.last_seq) {
        p.last_seq = seq;
        uint64_t hold = 6;
        if (char* at = std::strchr(names, '@')) {
          hold = std::max<uint64_t>(1, std::strtoull(at + 1, nullptr, 10));
          *at = 0;
        }
        Analog a;
        char copy[100];
        std::snprintf(copy, sizeof(copy), "%s", names);
        for (char* tok = std::strtok(copy, "+ "); tok != nullptr; tok = std::strtok(nullptr, "+ ")) {
          if (std::strcmp(tok, "LSUP") == 0) a.ly = 32767;
          if (std::strcmp(tok, "LSDOWN") == 0) a.ly = -32767;
          if (std::strcmp(tok, "LSLEFT") == 0) a.lx = -32767;
          if (std::strcmp(tok, "LSRIGHT") == 0) a.lx = 32767;
          if (std::strcmp(tok, "LT") == 0) a.lt = 255;
          if (std::strcmp(tok, "RT") == 0) a.rt = 255;
        }
        p.analog = a;
        p.buttons = ParseButtons(names);
        p.hold_until = frame + hold;
        REXLOG_INFO("[input] pad {} tap {:#06x} for {} frames", pad, p.buttons, hold);
      }
      std::fclose(f);
    }
  }
  if (frame >= p.hold_until) {
    if (analog) *analog = {};
    return 0;
  }
  if (analog) *analog = p.analog;
  return p.buttons;
}

}  // namespace

// XInputGetState(user r3, state r4): X_INPUT_STATE = packet u32, buttons u16,
// triggers 2x u8, sticks 4x s16 (big-endian).
extern "C" REX_FUNC(sub_823B9EC0) {
  const uint32_t user = ctx.r3.u32, state = ctx.r4.u32;
  if (user > 1 || state == 0 || !LiveActive(user)) {
    __imp__sub_823B9EC0(ctx, base);
    return;
  }
  const uint64_t frame = Frame();
  Analog a;
  const uint16_t buttons = Live(user, frame, &a);
  uint8_t* p = base + state;
  std::memset(p, 0, 16);
  p[0] = uint8_t(frame >> 24), p[1] = uint8_t(frame >> 16), p[2] = uint8_t(frame >> 8), p[3] = uint8_t(frame);
  p[4] = uint8_t(buttons >> 8), p[5] = uint8_t(buttons);
  p[6] = a.lt, p[7] = a.rt;
  p[8] = uint8_t(uint16_t(a.lx) >> 8), p[9] = uint8_t(uint16_t(a.lx));
  p[10] = uint8_t(uint16_t(a.ly) >> 8), p[11] = uint8_t(uint16_t(a.ly));
  ctx.r3.u64 = 0;   // connected
}

// XInputGetCapabilities(user r3, flags r4, caps r5): a live pad is a
// connected standard gamepad.
extern "C" REX_FUNC(sub_823B9EB8) {
  const uint32_t user = ctx.r3.u32, caps = ctx.r5.u32;
  if (user > 1 || caps == 0 || !LiveActive(user)) {
    __imp__sub_823B9EB8(ctx, base);
    return;
  }
  uint8_t* p = base + caps;
  std::memset(p, 0, 20);
  p[0] = 1;                       // XINPUT_DEVTYPE_GAMEPAD
  p[1] = 1;                       // XINPUT_DEVSUBTYPE_GAMEPAD
  std::memset(p + 4, 0xFF, 12);   // every button / axis
  ctx.r3.u64 = 0;
}

// XInputGetKeystroke(user r3, flags r4, keystroke r5): live pad 0 buttons as
// VK_PAD_* key-down / key-up events (VirtualKey u16, Unicode u16, Flags u16,
// UserIndex u8, HidCode u8, big-endian).
extern "C" REX_FUNC(sub_823B9F98) {
  const uint32_t user = ctx.r3.u32, out = ctx.r5.u32;
  if (!LiveActive(0) || out == 0 || (user != 0 && user != 0xFFu)) {
    __imp__sub_823B9F98(ctx, base);
    return;
  }
  static const struct { uint16_t bit, vk; } kKeys[] = {
      {0x0001, 0x5810}, {0x0002, 0x5811}, {0x0004, 0x5812}, {0x0008, 0x5813},
      {0x0010, 0x5814}, {0x0020, 0x5815}, {0x0040, 0x5816}, {0x0080, 0x5817},
      {0x0100, 0x5805}, {0x0200, 0x5804}, {0x1000, 0x5800}, {0x2000, 0x5801},
      {0x4000, 0x5802}, {0x8000, 0x5803}};
  static std::mutex mutex;
  static uint16_t reported = 0;
  const uint16_t now = Live(0, Frame(), nullptr);
  std::lock_guard<std::mutex> lock(mutex);
  for (const auto& key : kKeys) {
    if ((now ^ reported) & key.bit) {
      const bool down = (now & key.bit) != 0;
      reported = uint16_t(down ? (reported | key.bit) : (reported & ~key.bit));
      uint8_t* p = base + out;
      p[0] = uint8_t(key.vk >> 8), p[1] = uint8_t(key.vk);
      p[2] = p[3] = 0;
      p[4] = 0;
      p[5] = down ? 1 : 2;   // XINPUT_KEYSTROKE_KEYDOWN / KEYUP
      p[6] = p[7] = 0;
      ctx.r3.u64 = 0;
      return;
    }
  }
  ctx.r3.u64 = 0x10D2;   // ERROR_EMPTY
}
