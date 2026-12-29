// venus-b588: HIP stubs for the v0.2.45 Blackwell (SM120) q8_0 kernel entry points.
// The upstream added SM120-specific q8_0 paths called unconditionally from the shared engine code;
// on HIP/gfx1100 they are never eligible, so these stubs return the disabled path.
namespace strata::kernels {

bool native_q8_0_soa_sm120_enabled() {
    return false;
}

void* native_q8_0_tc_exact_v2_prepare(void* arg) {
    (void)arg;
    return nullptr;
}

void native_q8_0_tc_exact_v2_head(const void* a, const void* b, float* out, int x, int y, int z, void* ctx) {
    (void)a; (void)b; (void)out; (void)x; (void)y; (void)z; (void)ctx;
}

bool native_q8_0_soa_sm120_eligible(int rows, int cols) {
    (void)rows; (void)cols;
    return false;
}

}  // namespace strata::kernels
