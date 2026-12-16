// castle_crashers - online foundation hooks.
//
// The guest's menu action gate (sub_82053C70) takes a "requires a
// signed-in profile" flag in r7 (low byte). With no Xbox Live profile
// (our fake local profile is never Live-signed-in), the sealed body opens
// the 360 sign-in blade and blocks every LIVE action - the player sits on
// "Sign in to Xbox LIVE" forever. Clearing only that requirement byte and
// running the original body unchanged (same approach as the existing
// Castle Crashers ReXGlue port) lets the LIVE Game tab proceed to session
// creation/search, where the rendezvous client (next step) will answer.

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>

#include <rex/ppc/hook.h>

#include "generated/default/castle_crashers_pch.h"
#include "generated/default/castle_crashers_funcs.h"

REX_EXTERN(__imp__sub_82053C70);
REX_EXTERN(__imp__sub_82063758);
REX_EXTERN(__imp__sub_820D7EF8);
REX_EXTERN(__imp__sub_820D7F18);
REX_EXTERN(__imp__sub_820D7F38);
REX_EXTERN(__imp__sub_820D7F98);
REX_EXTERN(__imp__sub_820D7FA8);

// Guest XNet wrappers (session transport): connect / QoS listen /
// QoS lookup+search / QoS release / title XnAddr. Log entry+exit while
// the online layer is being reverse-engineered (see docs/ONLINE.md).
#define CC_NETLOG_HOOK(name)                                                       \
  REX_HOOK_RAW(name) {                                                             \
    static std::atomic<unsigned> logged{0};                                        \
    const unsigned n = logged.fetch_add(1, std::memory_order_relaxed);             \
    if (n < 200) {                                                                 \
      std::fprintf(stderr,                                                         \
                   "[netplay] " #name " enter lr=%08x r3=%08x r4=%08x r5=%08x "     \
                   "r6=%08x r7=%08x\n",                                            \
                   static_cast<unsigned>(ctx.lr), ctx.r3.u32, ctx.r4.u32,          \
                   ctx.r5.u32, ctx.r6.u32, ctx.r7.u32);                            \
      std::fflush(stderr);                                                         \
    }                                                                              \
    __imp__##name(ctx, base);                                                      \
    if (n < 200) {                                                                 \
      std::fprintf(stderr, "[netplay] " #name " exit r3=%08x\n", ctx.r3.u32);       \
      std::fflush(stderr);                                                         \
    }                                                                              \
  }

CC_NETLOG_HOOK(sub_820D7EF8)
CC_NETLOG_HOOK(sub_820D7F18)
CC_NETLOG_HOOK(sub_820D7F38)
CC_NETLOG_HOOK(sub_820D7F98)
CC_NETLOG_HOOK(sub_820D7FA8)
CC_NETLOG_HOOK(sub_820D7DD8)
CC_NETLOG_HOOK(sub_820D7EA0)
CC_NETLOG_HOOK(sub_820D7EA8)
CC_NETLOG_HOOK(sub_820D7EB8)
CC_NETLOG_HOOK(sub_820D7ED0)
CC_NETLOG_HOOK(sub_820D7EE8)
CC_NETLOG_HOOK(sub_820D7F08)
REX_EXTERN(__imp__sub_820B5A10);

// Privilege helper: finds a locally signed-in user, then calls
// XamUserCheckPrivilege(user, privilege, allowed*). Force success +
// allowed=1 on return so LIVE flows that gate on this helper proceed.
REX_HOOK_RAW(sub_820B5A10) {
  const u32 out_ptr = ctx.r5.u32;
  const unsigned n_in = ctx.r4.u32;
  __imp__sub_820B5A10(ctx, base);
  static std::atomic<unsigned> logged{0};
  if (logged.fetch_add(1, std::memory_order_relaxed) < 8) {
    std::fprintf(stderr, "[netplay] privilege helper priv=%u -> forced allowed (was r3=%08x)\n",
                 n_in, ctx.r3.u32);
    std::fflush(stderr);
  }
  if (out_ptr != 0) {
    REX_STORE_U32(out_ptr, 1u);
  }
  ctx.r3.u64 = 0;
}
REX_EXTERN(__imp__sub_8209D840);
REX_EXTERN(__imp__sub_82071280);

// Native-function registrar: r4 = function id, r5 = name string (guest ptr).
// Logging the table reveals the session-related native functions by name.
REX_HOOK_RAW(sub_8209D840) {
  static std::atomic<unsigned> logged{0};
  if (logged.fetch_add(1, std::memory_order_relaxed) < 300) {
    std::fprintf(stderr, "[netplay] register native id=%u name='%.*s'\n",
                 ctx.r4.u32, 48,
                 std::string(REX_LOAD_STRING(ctx.r5.u32, 48)).c_str());
    std::fflush(stderr);
  }
  __imp__sub_8209D840(ctx, base);
}

// AS -> native dispatcher. Logs args when CC_TRACE_DISPATCH=1.
REX_HOOK_RAW(sub_82071280) {
  static const bool trace = std::getenv("CC_TRACE_DISPATCH") != nullptr;
  if (trace) {
    static std::atomic<unsigned> logged{0};
    if (logged.fetch_add(1, std::memory_order_relaxed) < 3000) {
      std::fprintf(stderr,
                   "[netplay] dispatch lr=%08x r3=%08x r4=%08x r5=%08x r6=%08x r7=%08x\n",
                   static_cast<unsigned>(ctx.lr), ctx.r3.u32, ctx.r4.u32,
                   ctx.r5.u32, ctx.r6.u32, ctx.r7.u32);
      std::fflush(stderr);
    }
  }
  __imp__sub_82071280(ctx, base);
}
REX_EXTERN(__imp__sub_8213BC30);
REX_EXTERN(__imp__sub_820B5F50);

REX_HOOK_RAW(sub_8213BC30) {
  static std::atomic<unsigned> logged{0};
  const unsigned n = logged.fetch_add(1, std::memory_order_relaxed);
  if (n < 6) {
    std::fprintf(stderr, "[netplay] sub_8213BC30 enter lr=%08x r3=%08x r4=%08x r5=%08x\n",
                 static_cast<unsigned>(ctx.lr), ctx.r3.u32, ctx.r4.u32, ctx.r5.u32);
    std::fflush(stderr);
  }
  __imp__sub_8213BC30(ctx, base);
  if (n < 6) {
    std::fprintf(stderr, "[netplay] sub_8213BC30 exit r3=%08x\n", ctx.r3.u32);
    std::fflush(stderr);
  }
}

REX_HOOK_RAW(sub_820B5F50) {
  static std::atomic<unsigned> logged{0};
  const unsigned n = logged.fetch_add(1, std::memory_order_relaxed);
  if (n < 6) {
    std::fprintf(stderr, "[netplay] sub_820B5F50 enter lr=%08x r3=%08x r4=%08x r5=%08x\n",
                 static_cast<unsigned>(ctx.lr), ctx.r3.u32, ctx.r4.u32, ctx.r5.u32);
    std::fflush(stderr);
  }
  __imp__sub_820B5F50(ctx, base);
  if (n < 6) {
    std::fprintf(stderr, "[netplay] sub_820B5F50 exit r3=%08x\n", ctx.r3.u32);
    std::fflush(stderr);
  }
}
REX_EXTERN(__imp__sub_820B5A00);

// XamUserCheckPrivilege(user in r3, privilege id in r4, allowed* in r5):
// report success with allowed=1 for every privilege. This is the check
// behind "this gamer profile does not have multiplayer privileges".
// Defined in the exe (instead of the SDK's rexxam export) so guest calls
// to __imp__XamUserCheckPrivilege resolve here.
extern "C" REX_FUNC(__imp__XamUserCheckPrivilege) {
  static std::atomic<unsigned> logged{0};
  if (logged.fetch_add(1, std::memory_order_relaxed) < 8) {
    std::fprintf(stderr, "[netplay] CheckPrivilege user=%u priv=%u -> allowed\n",
                 ctx.r3.u32, ctx.r4.u32);
    std::fflush(stderr);
  }
  if (ctx.r5.u32 != 0) {
    REX_STORE_U32(ctx.r5.u32, 1u);
  }
  ctx.r3.u64 = 0;
}

// XamUserGetSigninState wrapper: SDK reports our local profile as
// state 1 (signed in locally, never Live). LIVE flows check for state 2
// through this wrapper and open the sign-in blade. Report Live (2) when
// locally signed in; direct __imp__ callers checking ==1 keep working.
REX_HOOK_RAW(sub_820B5A00) {
  __imp__sub_820B5A00(ctx, base);
  if (ctx.r3.u32 == 1u) {
    static std::atomic<unsigned> logged{0};
    if (logged.fetch_add(1, std::memory_order_relaxed) < 8) {
      std::fprintf(stderr,
                   "[netplay] signin state: local (1) -> Live (2) user=%u lr=%08x\n",
                   ctx.r3.u32, static_cast<unsigned>(ctx.lr));
      std::fflush(stderr);
    }
    ctx.r3.u32 = 2u;
  }
}

// Entry logging for the game-mode book handler that opens the LIVE
// notice / sign-in flow (sub_82063758) - tells us which path gates LIVE.
REX_HOOK_RAW(sub_82063758) {
  static std::atomic<unsigned> logged{0};
  const unsigned n = logged.fetch_add(1, std::memory_order_relaxed);
  if (n < 12) {
    std::fprintf(stderr,
                 "[netplay] mode-book handler lr=%08x r3=%08x r4=%u r5=%08x r6=%08x\n",
                 static_cast<unsigned>(ctx.lr), ctx.r3.u32, ctx.r4.u32,
                 ctx.r5.u32, ctx.r6.u32);
    std::fflush(stderr);
  }
  __imp__sub_82063758(ctx, base);
}
REX_EXTERN(__imp__sub_82053BC8);
REX_EXTERN(__imp__sub_82063C00);
REX_EXTERN(__imp__sub_82063DC8);
REX_EXTERN(__imp__sub_82063F18);

// Front-end SetMenu (r3 = menu system, r4 = menu index). The game-mode
// book's handler (sub_82063758) opens menu 18, "Sign In To Xbox LIVE…",
// for players without a Live sign-in bit, instead of starting the mode
// through sub_82063C00 / sub_82063F18 / sub_82063DC8 (by the mode u16 at
// menu-system+12: 0, 1 or 3). Take the signed-in path directly - our
// profile is local-only, and the rendezvous layer owns "online" now.
REX_HOOK_RAW(sub_82053BC8) {
  static std::atomic<unsigned> logged{0};
  const unsigned n = logged.fetch_add(1, std::memory_order_relaxed);
  if (n < 20) {
    std::fprintf(stderr, "[netplay] SetMenu r4=%u lr=%08x r3=%08x mode=%u\n",
                 ctx.r4.u32, static_cast<unsigned>(ctx.lr), ctx.r3.u32,
                 ctx.r3.u32 ? REX_LOAD_U16(ctx.r3.u32 + 12u) : 9999u);
    std::fflush(stderr);
  }
  if (ctx.r4.u32 == 18u && ctx.lr == 0x82063BF4u) {
    switch (REX_LOAD_U16(ctx.r3.u32 + 12u)) {
      case 0u:
        std::fprintf(stderr, "[netplay] LIVE notice skipped -> mode 0 path\n");
        ctx.lr = 0x82063BE4u;
        __imp__sub_82063C00(ctx, base);
        return;
      case 1u:
        std::fprintf(stderr, "[netplay] LIVE notice skipped -> mode 1 path\n");
        ctx.lr = 0x82063940u;
        __imp__sub_82063F18(ctx, base);
        return;
      case 3u:
        std::fprintf(stderr, "[netplay] LIVE notice skipped -> mode 3 path\n");
        ctx.lr = 0x82063AC8u;
        __imp__sub_82063DC8(ctx, base);
        return;
      default:
        break;
    }
  }
  __imp__sub_82053BC8(ctx, base);
}

REX_HOOK_RAW(sub_82053C70) {
  static std::atomic<unsigned> logged{0};
  const unsigned n = logged.fetch_add(1, std::memory_order_relaxed);
  if (n < 8 && (ctx.r7.u32 & 0xFFu) != 0) {
    std::fprintf(stderr,
                 "[netplay] profile gate: dropped sign-in requirement "
                 "(r7=%08x r6=%u r8=%u r9=%u r10=%u)\n",
                 ctx.r7.u32, ctx.r6.u32 & 0xFFu, ctx.r8.u32 & 0xFFu,
                 ctx.r9.u32 & 0xFFu, ctx.r10.u32 & 0xFFu);
    std::fflush(stderr);
  }
  ctx.r7.u64 = 0;
  __imp__sub_82053C70(ctx, base);
}
