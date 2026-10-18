// pacificrim - the SDK's XHash API (XHashBegin / XHashUpdate / XHashEnd,
// statically linked into the game) done on the host. The originals call the
// kernel's XeCryptSha* exports per hash type (0 SHA-1, 1 SHA-256, 2 SHA-384,
// 3 SHA-512); the runtime only stubs some of them, and the game signs its
// save with SHA-512 - every save then read back as "corrupted".
//   XHashBegin(type r3, handle* r4)          sub_823BAAA0
//   XHashUpdate(handle r3, data r4, size r5) sub_823BA990
//   XHashEnd(handle r3, digest r4, size r5)  sub_823BABB8 (size must be the digest's)
// Same results as the originals: 0, E_INVALIDARG 0x80070057, E_HANDLE
// 0x80070006.
#include "generated/default/pacificrim_init.h"

#include <map>
#include <memory>
#include <mutex>

#include <rex/logging.h>

#include "pr_sha.h"

namespace {
constexpr uint32_t kInvalidArg = 0x80070057u, kBadHandle = 0x80070006u;
std::mutex g_mutex;
std::map<uint32_t, std::unique_ptr<pr::sha::Hash>> g_hashes;
uint32_t g_next = 0x40000001u;   // odd, never 0 or -1 (the game's own handles were pointer ^ 1)
}  // namespace

extern "C" REX_FUNC(sub_823BAAA0) {
  const uint32_t type = ctx.r3.u32, out = ctx.r4.u32;
  if (out == 0 || type > 3) {
    ctx.r3.u64 = kInvalidArg;
    return;
  }
  std::lock_guard<std::mutex> lock(g_mutex);
  const uint32_t handle = g_next;
  g_next += 2;
  if (g_next == 0xFFFFFFFFu) g_next = 0x40000001u;
  g_hashes[handle] = std::make_unique<pr::sha::Hash>(int(type));
  REX_STORE_U32(out, handle);
  ctx.r3.u64 = 0;
}

extern "C" REX_FUNC(sub_823BA990) {
  const uint32_t handle = ctx.r3.u32, data = ctx.r4.u32, size = ctx.r5.u32;
  if (handle == 0 || handle == 0xFFFFFFFFu || data == 0 || size == 0) {
    ctx.r3.u64 = kInvalidArg;
    return;
  }
  std::lock_guard<std::mutex> lock(g_mutex);
  auto it = g_hashes.find(handle);
  if (it == g_hashes.end()) {
    ctx.r3.u64 = kBadHandle;
    return;
  }
  it->second->update(base + data, size);
  ctx.r3.u64 = 0;
}

extern "C" REX_FUNC(sub_823BABB8) {
  const uint32_t handle = ctx.r3.u32, out = ctx.r4.u32, size = ctx.r5.u32;
  if (handle == 0 || handle == 0xFFFFFFFFu) {
    ctx.r3.u64 = kInvalidArg;
    return;
  }
  std::lock_guard<std::mutex> lock(g_mutex);
  auto it = g_hashes.find(handle);
  if (it == g_hashes.end()) {
    ctx.r3.u64 = kBadHandle;
    return;
  }
  if (out != 0 && size != 0) {
    if (size != it->second->digest_size()) {
      ctx.r3.u64 = kInvalidArg;
      return;
    }
    const std::vector<uint8_t> d = it->second->finish();
    std::memcpy(base + out, d.data(), d.size());
  }
  g_hashes.erase(it);
  ctx.r3.u64 = 0;
}
