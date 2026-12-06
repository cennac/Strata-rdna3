// include/strata/core/q4_opt.hpp - the Qwen4-35B-A3B (q4_lite shape) decode / prefill speed-ups ported from alesha-pro/Strata qwen4-opt (0d42d69f1a).
//
// STRATA_Q4_OPT is defined by cmake/strata_geometry.cmake for the q4_lite shape only.  Every other build (Flash-Next, Qwen3.6, Ling, Hy4, Inkling, SYCL ...)
// leaves it undefined and compiles the text it had before: the changes sit inside #ifdef STRATA_Q4_OPT, and `q4_opt_enabled()` is a constant false there.
// In a q4_lite build STRATA_Q4_OPT=0 in the environment switches the changes off again (the unpatched engine's paths, for an A/B on the same binary).
#pragma once

#include <cstdlib>

namespace strata::core {

#ifdef STRATA_Q4_OPT
inline bool q4_opt_enabled() {
    static const bool on = [] { const char* v = std::getenv("STRATA_Q4_OPT"); return v == nullptr || v[0] != '0'; }();
    return on;
}
#else
constexpr bool q4_opt_enabled() { return false; }
#endif

/// The Qwen4-35B-A3B router handles 256 experts and selects eight.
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
    return (draft ? draft_on : target_on) && q4_opt_enabled() && n_expert == 256 && k == 8;
#else
    (void)n_expert;
    (void)k;
    (void)draft;
    return false;
#endif
}

}  // namespace strata::core
