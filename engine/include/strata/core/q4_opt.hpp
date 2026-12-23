// include/strata/core/q4_opt.hpp - the Qwen4-35B-A3B (q4_lite shape) decode / prefill speed-ups ported from alesha-pro/Strata qwen4-opt (0d42d69f1a).
//
// STRATA_Q4_OPT is defined by cmake/strata_geometry.cmake for the q4_lite shape only.  Every other build (Flash-Next, Qwen3.6, Ling, Hy4, Inkling, SYCL ...)
// leaves it undefined and compiles the text it had before: the changes sit inside #ifdef STRATA_Q4_OPT, and `q4_opt_enabled()` is a constant false there.
// In a q4_lite build STRATA_Q4_OPT=0 in the environment switches the changes off again (the unpatched engine's paths, for an A/B on the same binary).
//
// On HIP the fork arms the paths with -DSTRATA_HIP_Q4_OPT=ON (cmake; upstream 0.2.29 compiles the macro into every HIP q4_lite build instead) and serves
// them on every card by default (RDNA3 b554: the dual RX 7900 XTX Qwen4 build), STRATA_Q4_OPT=0 switching them off.  Upstream 0.2.29 adds its STRATA_RDNA23
// cards (RX 7900 XT / RX 6700 XT, rdna23_active(), strata/core/rdna23_opt.hpp) and, with -DSTRATA_HALO_Q4_BUILD=ON (off by default), the Strix Halo with
// STRATA_HALO_Q4=1 (gfx1151, 40 CUs, integrated: strata/core/halo_q4.hpp); both are honoured here and keep upstream's refusal on every other card.  A
// gfx1100 or any other card in a build without the fork's opt-in runs what a build without the macro ran.  STRATA_HALO_Q4_EXACT=1 keeps the bitwise parts
// only (the 256 x 8 router on the logits rounds its weights differently from router_top10: q4_router_fast is false there).  Upstream 0.2.37 additionally gates the paths on the RX 7900 XTX with STRATA_XTX_Q4=1 (xtx_q4.hpp), honoured below like the other upstream gates.
#pragma once

#include "strata/core/q4_arch_switch.hpp"

#include <cstdlib>

#if defined(STRATA_USE_HIP) || defined(__HIPCC__)
#include "strata/core/rdna23_opt.hpp"
#include "strata/core/r9700_q4.hpp"
#if defined(STRATA_Q4_OPT)
#include "strata/core/xtx_q4.hpp"
#endif
#if defined(STRATA_Q4_OPT) && defined(STRATA_HALO_Q4_BUILD)
#include "strata/core/halo_q4.hpp"
#endif
#endif

namespace strata::core {

#if defined(STRATA_Q4_OPT)
inline bool q4_opt_enabled() {
#if defined(STRATA_USE_HIP) || defined(__HIPCC__)
    // The HIP q4_lite build defines STRATA_Q4_OPT only so the STRATA_RDNA23 cards (RX 7900 XT; RX 6700 XT, RX 6750 XT, RX 6700, RX 6800 XT)
    // and the RX 7900 XTX (STRATA_XTX_Q4=1) can take these paths: on HIP they are on only where rdna23_active() / xtx_q4_active() say so,
    // and STRATA_Q4_OPT=0 switches them off there. Every other AMD card runs what a build without the macro ran (0.1.75.1), whatever
    // STRATA_Q4_OPT says; the compile-time-only sites (native_bf16.cu, verify_kernels.cu) ask this through their `fast` bits.
    static const bool env_off = [] {
        const char* v = std::getenv("STRATA_Q4_OPT");
        return v != nullptr && v[0] == '0';
    }();
    if (env_off) return false;
    if (strata::core::rdna23_active()) return true;   // upstream 0.2.29: the RX 7900 XT / RX 6700 XT bundle (STRATA_RDNA23=1)
    if (strata::core::r9700_q4_active() && !strata::core::r9700_q4_exact()) return true;   // upstream 0.2.32
    if (strata::core::xtx_q4_active()) return true;
    if (strata::core::q4_arch_enabled()) return true;   // upstream 0.2.30: the STRATA_Q4_ARCH=1 gate (q4_arch_switch.hpp)
#if defined(STRATA_HALO_Q4_BUILD)
    return strata::core::halo_q4_active();   // the Strix Halo build: upstream's gate (STRATA_HALO_Q4=1 on a gfx1151); a build without STRATA_HALO_Q4_BUILD never asks
#else
    return true;   // the fork's opt-in HIP build (-DSTRATA_HIP_Q4_OPT=ON): every card takes the paths, STRATA_Q4_OPT=0 turns them off (b554)
#endif
#else
    static const bool on = [] { const char* v = std::getenv("STRATA_Q4_OPT"); return v == nullptr || v[0] != '0'; }();
    return on;
#endif
}
#else
constexpr bool q4_opt_enabled() { return false; }
#endif

/// a q4_lite speed-up that does not round exactly as the path it replaces: on CUDA and the fork's opt-in HIP builds whenever
/// q4_opt_enabled() (as before); on the HIP Strix Halo build not under STRATA_HALO_Q4_EXACT=1, and under STRATA_Q4_ARCH=1 not under STRATA_Q4_ARCH_EXACT=1 / STRATA_EXACT=1
#if defined(STRATA_Q4_OPT) && defined(STRATA_HALO_Q4_BUILD)
inline bool q4_opt_lossy() { return q4_opt_enabled() && !halo_q4_exact() && !r9700_q4_exact() && !(q4_arch_enabled() && q4_arch_exact()); }
#elif defined(STRATA_USE_HIP) || defined(__HIPCC__)
inline bool q4_opt_lossy() { return q4_opt_enabled() && !r9700_q4_exact() && !(q4_arch_enabled() && q4_arch_exact()); }
#else
inline bool q4_opt_lossy() { return q4_opt_enabled() && !(q4_arch_enabled() && q4_arch_exact()); }
#endif

/// The Qwen4-35B-A3B router handles 256 experts and selects eight (the fused router and plan kernels exist for this shape only).  The fork keeps the
/// target / draft split of b554 (STRATA_Q4_FAST_ROUTER, STRATA_Q4_FAST_DRAFT_ROUTER; upstream 0.2.29 has one gate here).  The router on the logits
/// picks the same experts as router_top10 but its weights are within fp32 rounding of it: a lossy part.
inline bool q4_router_fast(long long n_expert, long long k, bool draft = false) {
#ifdef STRATA_Q4_OPT
    static const bool target_on = [] {
        const char* value = std::getenv("STRATA_Q4_FAST_ROUTER");
        return value == nullptr || value[0] != '0';
    }();
    static const bool draft_on = [] {
        const char* value = std::getenv("STRATA_Q4_FAST_DRAFT_ROUTER");
        return value == nullptr ? target_on : value[0] != '0';
    }();
    return (draft ? draft_on : target_on) && q4_opt_lossy() && n_expert == 256 && k == 8;
#else
    (void)n_expert;
    (void)k;
    (void)draft;
    return false;
#endif
}

}  // namespace strata::core
