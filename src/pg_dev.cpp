// Developer tools: guest memory dumps for offline analysis (on each swap), and the game's own
// debug menus.
#include "pg_dev.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ppc.h>

REXCVAR_DEFINE_STRING(dump_memory, "", "Developer",
                      "Write a range of guest memory to this file at dump_memory_frame");
REXCVAR_DEFINE_STRING(dump_memory_range, "0x82000000+0xE30000", "Developer",
                      "Guest range for dump_memory: start+size in hex (default: the game image)");
REXCVAR_DEFINE_INT32(dump_memory_frame, 600, "Developer", "Frame at which dump_memory is written");
REXCVAR_DEFINE_BOOL(debug_menus, false, "Developer",
                    "Show the game's debug menus (Debug Options in the pause menu, Debug Level "
                    "Select in the career menu), as on a development build");

namespace pg::dev {

void OnSwap(uint8_t* base) {
  static uint32_t frame = 0;
  ++frame;
  const std::string path = REXCVAR_GET(dump_memory);
  if (path.empty() || frame != uint32_t(REXCVAR_GET(dump_memory_frame))) return;
  unsigned long long start = 0, size = 0;
  if (std::sscanf(REXCVAR_GET(dump_memory_range).c_str(), "%llx+%llx", &start, &size) != 2 ||
      start > 0xFFFFFFFFull || size > 0x100000000ull - start) {
    REXLOG_WARN("dump_memory_range must be start+size in hex");
    return;
  }
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(base + start), std::streamsize(size));
  out.flush();
  if (!out) {
    REXLOG_WARN("Could not write the memory dump to {}", path);
    return;
  }
  REXLOG_INFO("Dumped guest 0x{:08X}+0x{:X} to {} at frame {}", start, size, path, frame);
}

}  // namespace pg::dev

// The startup script sets ui_show_debug_menus to 1 only when not running from a disc (the CD
// script function), and the menus check it with IsTrue (sub_82452630). With --debug_menus that
// one check answers true; CD itself, used in many other places, stays as it is. IsTrue's
// argument is the unnamed name in its parameter struct: the first component (word +4) holds
// it at +8.
extern "C" void __imp__sub_82452630(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_82452630(PPCContext& __restrict ctx, uint8_t* base) {
  constexpr uint32_t kUiShowDebugMenus = 0x9EAE24CF;
  const auto load = [base](uint32_t address) {
    uint32_t value;
    std::memcpy(&value, base + address, sizeof(value));
    return __builtin_bswap32(value);
  };
  const uint32_t params = ctx.r3.u32;
  if (REXCVAR_GET(debug_menus) && params && params < 0xE0000000u) {
    const uint32_t component = load(params + 4);
    if (component && component < 0xE0000000u && load(component + 8) == kUiShowDebugMenus) {
      ctx.r3.u64 = 1;
      return;
    }
  }
  __imp__sub_82452630(ctx, base);
}
