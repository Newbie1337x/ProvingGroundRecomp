// TEMP probe for the photo goals (#9): RenderTracking_GetResults (sub_82462E00) sums a virtual
// call (vtable +212) over the object's meshes for one material, halves it and divides by the
// viewport area. Logs which functions answer and what the goal gets.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <rex/logging.h>
#include <rex/ppc.h>

namespace {
uint32_t Load(const uint8_t* base, uint32_t address) {
  uint32_t value;
  std::memcpy(&value, base + address, 4);
  return __builtin_bswap32(value);
}

void LogObject(const uint8_t* base, const char* what, uint32_t object) {
  if (!object || object >= 0xE0000000u) return;
  const uint32_t vtable = Load(base, object);
  if (!vtable || vtable >= 0xE0000000u) return;
  REXLOG_INFO("RenderTracking probe: {} object {:08X} vtable {:08X} +204 {:08X} +212 {:08X}",
              what, object, vtable, Load(base, vtable + 204), Load(base, vtable + 212));
}
}  // namespace

extern "C" void __imp__sub_823A6820(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_823A6820(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t caller = uint32_t(ctx.lr);
  __imp__sub_823A6820(ctx, base);
  if (caller == 0x82462F24) LogObject(base, "GetResults mesh", ctx.r3.u32);
  if (caller == 0x82462A9C) LogObject(base, "Enable mesh", ctx.r3.u32);
}

extern "C" void __imp__sub_82335B98(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_82335B98(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t caller = uint32_t(ctx.lr);
  __imp__sub_82335B98(ctx, base);
  if (caller == 0x82462F9C && ctx.r3.u32) {
    LogObject(base, "GetResults other", Load(base, ctx.r3.u32 + 52));
  }
}

extern "C" void __imp__sub_82462980(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_82462980(PPCContext& __restrict ctx, uint8_t* base) {
  REXLOG_INFO("RenderTracking probe: Enable");
  __imp__sub_82462980(ctx, base);
}

extern "C" void __imp__sub_82330000(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_82330000(PPCContext& __restrict ctx, uint8_t* base) {
  if (uint32_t(ctx.lr) == 0x824630C8) {
    REXLOG_INFO("RenderTracking probe: GetResults samples/2 {} area {} -> pcnt {} (x1000 = {})",
                ctx.f13.f64, ctx.f0.f64, ctx.f1.f64, ctx.f1.f64 * 1000);
  }
  __imp__sub_82330000(ctx, base);
}

