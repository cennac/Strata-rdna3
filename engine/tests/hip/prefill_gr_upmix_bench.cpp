// tests/hip/prefill_gr_upmix_bench.cpp - the hyper-connection read's up projection with the mix as its epilogue (gr_upmix,
// STRATA_HC_UPMIX: lo16 [T, 256] @ w_up [4 x 2048, 256] -> the gate of every (token, column, stream), mixed with R, rs and w)
// timed at the prompt path's shape, with checksums of its outputs so that the variants the environment picks can be compared bit
// for bit: run it once per setting (STRATA_HC_UPMIX_D64=0 / 1, STRATA_HC_UPMIX_T=256 / 512) and compare the three checksum lines.
//   gr_upmix_bench [T=16384] [reps=20] [--ref]     exit 0, 2 on an allocation or launch failure, 77 without a gfx11 card
// --ref (T <= 256) checks `mixed` against an FP64 host reference: how many elements are off by more than 1e-3, the worst one,
// and where they sit (row quarter x column quarter).  UPMIX_BENCH_ONEHOT=1 feeds lo16 row-hot rows (lo16[t][k] = k == t % 256)
// and w_up small integers, so every gate is sigmoid(w_up[c][n][t]) exactly and a wrong element can be named: the reference
// search says which token's or column's gate the element carries (a layout error shows as a permutation).
#include "strata/prefill/kernels.hpp"

#include <cuda_runtime.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace {
constexpr int N = 2048, HC = 4, D = N * HC, LR = 256;
bool ck(cudaError_t e, const char* what) {
    if (e != cudaSuccess) { std::printf("FAIL: %s: %s\n", what, cudaGetErrorString(e)); return false; }
    return true;
}
uint64_t fnv(const void* p, size_t n, uint64_t h = 1469598103934665603ull) {
    const uint8_t* b = (const uint8_t*) p;
    for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    return h;
}
uint16_t bf16(float f) {   // round to nearest even, as the library's bf() does for finite inputs
    uint32_t x;
    std::memcpy(&x, &f, 4);
    x += 0x7fffu + ((x >> 16) & 1u);
    return (uint16_t) (x >> 16);
}
}  // namespace

int main(int argc, char** argv) {
    const int64_t T = argc > 1 ? std::atoll(argv[1]) : 16384;
    const int reps = argc > 2 && argv[2][0] != '-' ? std::atoi(argv[2]) : 20;
    bool ref = false;
    for (int i = 1; i < argc; ++i)
        if (!std::strcmp(argv[i], "--ref")) ref = true;
    const char* oh_env = std::getenv("UPMIX_BENCH_ONEHOT");
    const bool onehot = oh_env != nullptr && oh_env[0] == '1';
    int ndev = 0;
    if (cudaGetDeviceCount(&ndev) != cudaSuccess || ndev == 0) { std::printf("SKIP: no GPU\n"); return 77; }
    std::mt19937 rng(11);
    std::normal_distribution<float> nd(0.f, 1.f);
    std::vector<uint16_t> lo16((size_t) T * LR), wu((size_t) HC * N * LR), mixed16((size_t) T * N), mixed_h((size_t) T * N);
    std::vector<float> R((size_t) T * D), rs((size_t) T * HC), w((size_t) HC * N), mixed((size_t) T * N);
    for (int64_t t = 0; t < T; ++t)
        for (int k = 0; k < LR; ++k)
            lo16[t * LR + k] = onehot ? bf16(k == t % LR ? 1.f : 0.f) : bf16(std::fabs(nd(rng)) * 0.5f);   // silu outputs: 0 .. about 1
    for (size_t i = 0; i < wu.size(); ++i) wu[i] = onehot ? bf16((float) (i % 5) - 2.f) : bf16(nd(rng) * 0.05f);
    for (auto& v : R) v = nd(rng);
    for (auto& v : rs) v = 0.5f + 0.1f * nd(rng);
    for (auto& v : w) v = 0.5f + 0.1f * nd(rng);
    uint16_t *dlo = nullptr, *dwu = nullptr, *dm16 = nullptr, *dmh = nullptr;
    float *dR = nullptr, *drs = nullptr, *dw = nullptr, *dm = nullptr;
    bool ok = ck(cudaMalloc(&dlo, lo16.size() * 2), "lo16") && ck(cudaMalloc(&dwu, wu.size() * 2), "w_up") &&
              ck(cudaMalloc(&dm16, mixed16.size() * 2), "mixed16") && ck(cudaMalloc(&dmh, mixed_h.size() * 2), "mixed_h") &&
              ck(cudaMalloc(&dR, R.size() * 4), "R") && ck(cudaMalloc(&drs, rs.size() * 4), "rs") &&
              ck(cudaMalloc(&dw, w.size() * 4), "w") && ck(cudaMalloc(&dm, mixed.size() * 4), "mixed");
    if (!ok) return 2;
    cudaMemcpy(dlo, lo16.data(), lo16.size() * 2, cudaMemcpyHostToDevice);
    cudaMemcpy(dwu, wu.data(), wu.size() * 2, cudaMemcpyHostToDevice);
    cudaMemcpy(dR, R.data(), R.size() * 4, cudaMemcpyHostToDevice);
    cudaMemcpy(drs, rs.data(), rs.size() * 4, cudaMemcpyHostToDevice);
    cudaMemcpy(dw, w.data(), w.size() * 4, cudaMemcpyHostToDevice);
    cudaStream_t s;
    cudaStreamCreate(&s);
    if (!strata::prefill::gr_upmix(dlo, dwu, dR, drs, dw, dm, dm16, dmh, T, s, false)) {
        std::printf("FAIL: gr_upmix did not run on this card\n");
        return 2;
    }
    if (!ck(cudaStreamSynchronize(s), "sync")) return 2;
    std::vector<float> om(mixed.size());
    std::vector<uint16_t> om16(mixed16.size()), omh(mixed_h.size());
    cudaMemcpy(om.data(), dm, om.size() * 4, cudaMemcpyDeviceToHost);
    cudaMemcpy(om16.data(), dm16, om16.size() * 2, cudaMemcpyDeviceToHost);
    cudaMemcpy(omh.data(), dmh, omh.size() * 2, cudaMemcpyDeviceToHost);
    std::printf("checksum mixed %016llx mixed16 %016llx mixed_h %016llx\n", (unsigned long long) fnv(om.data(), om.size() * 4),
                (unsigned long long) fnv(om16.data(), om16.size() * 2), (unsigned long long) fnv(omh.data(), omh.size() * 2));
    if (ref && T <= 256) {
        auto bf = [](uint16_t h) { const uint32_t u = (uint32_t) h << 16; float f; std::memcpy(&f, &u, 4); return (double) f; };
        // token t's R, rs and w with the gates of (gt, gn): the gates in FP64 from the same BF16 inputs
        auto mix_of = [&](int64_t t, int n, int64_t gt, int gn) {
            double m = 0;
            for (int c = 0; c < HC; ++c) {
                double g = 0;
                for (int k = 0; k < LR; ++k) g += bf(lo16[gt * LR + k]) * bf(wu[((size_t) c * N + gn) * LR + k]);
                m += (double) R[t * D + c * N + n] * (double) rs[t * HC + c] * (double) w[c * N + n] / (1.0 + std::exp(-g));
            }
            return m / HC;
        };
        long long bad = 0, bad16 = 0, grp[4][4] = {};
        double worst = 0;
        int64_t wt = -1;
        int wn = -1;
        std::vector<double> want((size_t) T * N);
        std::vector<char> off((size_t) T * N);
        for (int64_t t = 0; t < T; ++t) {
            for (int n = 0; n < N; ++n) {
                const double m = mix_of(t, n, t, n), d = std::fabs((double) om[t * N + n] - m) / (1.0 + std::fabs(m));
                want[t * N + n] = m;
                if (d > 1e-3) {
                    off[t * N + n] = 1;
                    ++bad;
                    ++grp[std::min(3, (int) (t * 4 / T))][n * 4 / N];
                    if (d > worst) { worst = d; wt = t; wn = n; }
                }
                if (mixed16.empty() || om16[t * N + n] != bf16(om[t * N + n])) ++bad16;
            }
        }
        std::printf("reference: %lld of %lld elements of mixed off by more than 1e-3 (worst %.3e at t=%lld n=%d); "
                    "mixed16 not the image of mixed at %lld; by row quarter (lines) x column quarter:\n",
                    bad, (long long) T * N, worst, (long long) wt, wn, bad16);
        for (int a = 0; a < 4; ++a)
            std::printf("  %lld %lld %lld %lld\n", grp[a][0], grp[a][1], grp[a][2], grp[a][3]);
        if (onehot) {   // the first wrong elements: whose gate does each carry (its own 64-token block and 64-column block searched)
            int shown = 0;
            for (int64_t t = 0; t < T && shown < 16; ++t) {
                for (int n = 0; n < N && shown < 16; ++n) {
                    if (!off[t * N + n]) continue;
                    const double got = om[t * N + n], tol = 1e-4 * (1.0 + std::fabs(got));
                    const int64_t b0 = (t / 64) * 64, b1 = std::min<int64_t>(T, b0 + 64);
                    const int c0 = (n / 64) * 64;
                    int64_t ft = -1;
                    int fn = -1;
                    for (int64_t gt = b0; gt < b1 && ft < 0; ++gt)
                        if (std::fabs(got - mix_of(t, n, gt, n)) <= tol) ft = gt;
                    for (int gn = c0; gn < c0 + 64 && fn < 0; ++gn)
                        if (std::fabs(got - mix_of(t, n, t, gn)) <= tol) fn = gn;
                    std::printf("  t=%lld n=%d: got %.6f, want %.6f - the gate of token %lld, of column %d\n",
                                (long long) t, n, got, want[t * N + n], (long long) ft, fn);
                    ++shown;
                }
            }
        }
    }
    cudaEvent_t e0, e1;
    cudaEventCreate(&e0);
    cudaEventCreate(&e1);
    float best = 1e30f, sum = 0;
    for (int r = 0; r < reps; ++r) {
        cudaEventRecord(e0, s);
        strata::prefill::gr_upmix(dlo, dwu, dR, drs, dw, dm, dm16, dmh, T, s, false);
        cudaEventRecord(e1, s);
        cudaEventSynchronize(e1);
        float ms = 0;
        cudaEventElapsedTime(&ms, e0, e1);
        best = ms < best ? ms : best;
        sum += ms;
    }
    if (!ck(cudaGetLastError(), "launch")) return 2;
    // bytes at best: R read, lo16 read, the fp32 / BF16 / FP16 images written (w and rs are small)
    const double gb = ((double) T * D * 4 + (double) T * LR * 2 + (double) T * N * (4 + 2 + 2)) / 1e9;
    std::printf("gr_upmix T=%lld: best %.3f ms, mean %.3f ms, %.0f GB/s at best (%.2f GB moved)\n", (long long) T, best, sum / reps,
                gb / (best * 1e-3), gb);
    return 0;
}
