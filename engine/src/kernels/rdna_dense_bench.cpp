// rdna_dense_bench.cpp - the engine's dense decode projections timed on the model's real shapes.
//
// The launch is native_mmvq's own dispatcher, so whatever kernel the engine would run for the type, the shape and
// the column count runs here (the dispatch follows the process's environment: STRATA_RDNA_Q6K, STRATA_RDNA_KQ_ALL,
// STRATA_MMVF_ROWS, ...).  A 7900 XTX hides 96 MiB of Infinity Cache behind VRAM: a launch repeated over one matrix
// would read the cache, not memory.  So copies of the matrix are cycled - together at least 384 MiB - and every
// timed launch reads memory the last ones did not touch, as in a window where each weight is read once.
//
// usage: rdna_dense_bench [gpu-index] [type-filter]
//   one line per (type, n_in, n_out, cols): BENCH type= in= out= cols= us= gbps= bytes= copies= rdna= what=
//   rdna= tells whether the RDNA kernel took the launch.
// usage: rdna_dense_bench [gpu-index] parity
//   Every column of a multi-column launch of the RDNA Q6_K / Q4_K / Q5_K / IQ4_XS kernels against the same column
//   launched alone (the contract of native_mmvq's multi-column layout): short rows, single-digit and odd row counts,
//   with and without a fused second matrix, 2..16 columns, eager and replayed from a captured graph.
//   MISMATCH type= in= out= out2= cols= graph= column= row= ref= got=   for every difference, then
//   parity: checks= mismatches=
#include "strata/kernels/native_mmvq.hpp"
#include <cuda_runtime.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>
namespace K = strata::kernels;
namespace strata::kernels {
// rdna_mmvq.cu: the RDNA kernels themselves, behind native_mmvq's dispatcher
bool rdna_q6k_mmvq2(const void* w, const void* xq, float* y, int n_in, int n_out, int ncols, void* stream,
                    const void* w2, float* y2, int n_out2);
bool rdna_kq_mmvq2(int type, const void* w, const void* xq, float* y, int n_in, int n_out, int ncols, void* stream,
                   const void* w2, float* y2, int n_out2);
}

// _Exit: after a faulted launch the runtime's own shutdown may not return
static void check(cudaError_t e) {
    if (e != cudaSuccess) {
        std::fprintf(stderr, "%s\n", cudaGetErrorString(e));
        std::fflush(stdout);
        std::_Exit(2);
    }
}
static void require(bool ok, const char* what) {
    if (!ok) { std::fprintf(stderr, "%s\n", what); std::fflush(stdout); std::_Exit(2); }
}
template<class T> T* allocate(size_t n) { T* p; check(cudaMalloc((void**)&p, n * sizeof(T))); return p; }

struct Shape { int type, n_in, n_out; const char* what; };

static double block_bytes(int type) {
    switch (type) {
        case 2: case 20: case 42: return 18.0 / 32;    // Q4_0, IQ4_NL, Q2_0
        case 6: return 22.0 / 32;                      // Q5_0
        case 8: return 34.0 / 32;                      // Q8_0
        case 12: return 144.0 / 256;                   // Q4_K
        case 13: return 176.0 / 256;                   // Q5_K
        case 14: return 210.0 / 256;                   // Q6_K
        case 21: return 110.0 / 256;                   // IQ3_S
        case 23: return 136.0 / 256;                   // IQ4_XS
        default: return 0.0;
    }
}

static bool rdna_run(int type, const void* w, const void* xq, float* y, int n_in, int n_out, int ncols, cudaStream_t s,
                     const void* w2, float* y2, int n_out2) {
    return type == 14 ? K::rdna_q6k_mmvq2(w, xq, y, n_in, n_out, ncols, s, w2, y2, n_out2)
                      : K::rdna_kq_mmvq2(type, w, xq, y, n_in, n_out, ncols, s, w2, y2, n_out2);
}

// Random blocks with every scale field a small normal FP16, so that the sums stay finite whatever the data.
static void fill_weights(std::vector<uint8_t>& w, int type, std::mt19937& rng) {
    for (auto& v : w) v = uint8_t(rng());
    const size_t bs = size_t(block_bytes(type) * 256);
    const int scale_at[2] = {type == 14 ? 208 : 0, 2};
    const int scales = type == 12 || type == 13 ? 2 : 1;   // d / dmin
    for (size_t i = 0; i < w.size(); i += bs)
        for (int k = 0; k < scales; ++k) {
            const uint16_t scale = uint16_t(0x2000 + rng() % 64);
            std::memcpy(w.data() + i + scale_at[k], &scale, 2);
        }
}

static int bench(int argc, char** argv) {
    const int only = argc > 2 ? std::atoi(argv[2]) : 0;
    cudaStream_t stream; check(cudaStreamCreate(&stream));
    cudaEvent_t a, b; check(cudaEventCreate(&a)); check(cudaEventCreate(&b));
    std::mt19937 rng(1911); std::normal_distribution<float> normal(0, 1);
    const Shape shapes[] = {
        {14, 2560, 10240, "attn_qkv Q6_K"},   {14, 2560, 6144, "attn_gate z Q6_K"},   {14, 6144, 2560, "ssm_out Q6_K"},
        {14, 2560, 512, "attn_k/v Q6_K"},     {23, 2560, 12288, "attn_q IQ4_XS"},      {12, 6144, 2560, "attn_output Q4_K"},
        {13, 2560, 10240, "qkv Q5_K"},        {13, 2560, 6144, "z Q5_K"},              {13, 6144, 2560, "out Q5_K"},
        {12, 2560, 10240, "qkv Q4_K"},        {12, 2560, 6144, "z Q4_K"},              {23, 2560, 6144, "z IQ4_XS"},
        {23, 6144, 2560, "out IQ4_XS"},       {8, 2560, 10240, "qkv Q8_0"},            {8, 2560, 6144, "z Q8_0"},
        {8, 6144, 2560, "out Q8_0"},          {8, 2560, 12288, "q q8_0"},
        {14, 2560, 248320, "head Q6_K"},
    };
    {   // a card clocks down while the engine is stopped: load it for a moment before anything is timed
        const int n_in = 2560, n_out = 10240, nc = 4;
        const size_t bytes = size_t(n_out) * (n_in / 256) * 210;
        auto dw = allocate<uint8_t>(bytes);
        auto dq = allocate<uint8_t>(K::native_q8_1_bytes(n_in, nc));
        auto dx = allocate<float>(size_t(n_in) * nc);
        auto dy = allocate<float>(size_t(n_out) * nc);
        check(cudaMemset(dw, 0x3c, bytes));
        check(cudaMemset(dx, 0, size_t(n_in) * nc * 4));
        K::native_quantize_q8_1(dx, dq, n_in, nc, stream); check(cudaStreamSynchronize(stream));
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds(600)) {
            for (int i = 0; i < 64; ++i) K::native_mmvq(14, dw, dq, dy, n_in, n_out, nc, stream);
            check(cudaStreamSynchronize(stream));
        }
        check(cudaFree(dw)); check(cudaFree(dq)); check(cudaFree(dx)); check(cudaFree(dy));
    }
    for (const Shape& s : shapes) {
        if (only && s.type != only) continue;
        const double bb = block_bytes(s.type);
        const int div = (s.type >= 12 && s.type != 20 && s.type != 42) ? 256 : 32;
        const size_t row_blocks = size_t(s.n_in / div), block_of = size_t(bb * div);   // blocks per row, bytes per block
        const size_t matrix_bytes = row_blocks * size_t(s.n_out) * block_of;
        if (matrix_bytes > (size_t) 600 << 20) continue;   // nothing of the model is that large; the head (522 MiB) runs with one copy
        int copies = int(std::max<size_t>(1, ((size_t) 384 << 20) / matrix_bytes));
        if (copies > 2048) copies = 2048;
        std::vector<uint8_t> weights(matrix_bytes);
        fill_weights(weights, s.type, rng);
        std::vector<float> x(size_t(s.n_in) * 16);
        for (auto& v : x) v = normal(rng);
        auto dw = allocate<uint8_t>(weights.size() * copies), dq = allocate<uint8_t>(K::native_q8_1_bytes(s.n_in, 16));
        auto dx = allocate<float>(x.size()), dy = allocate<float>(size_t(s.n_out) * 16);
        for (int c = 0; c < copies; ++c)
            check(cudaMemcpy(dw + weights.size() * c, weights.data(), weights.size(), cudaMemcpyHostToDevice));
        check(cudaMemcpy(dx, x.data(), x.size() * 4, cudaMemcpyHostToDevice));
        K::native_quantize_q8_1(dx, dq, s.n_in, 16, stream); check(cudaStreamSynchronize(stream));
        for (int nc = 1; nc <= 5; ++nc) {
            auto once = [&](int c) { K::native_mmvq(s.type, dw + weights.size() * c, dq, dy, s.n_in, s.n_out, nc, stream); };
            const bool rdna = rdna_run(s.type, dw, dq, dy, s.n_in, s.n_out, nc, stream, nullptr, nullptr, 0);
            for (int c = 0; c < std::min(copies, 20); ++c) once(c);
            check(cudaGetLastError()); check(cudaStreamSynchronize(stream));
            double best = 1e30;
            for (int round = 0; round < 3; ++round) {
                check(cudaEventRecord(a, stream));
                for (int c = 0; c < copies; ++c) once(c);
                check(cudaEventRecord(b, stream)); check(cudaEventSynchronize(b));
                float ms; check(cudaEventElapsedTime(&ms, a, b));
                best = std::min(best, double(ms) / copies);
            }
            const double bytes = double(matrix_bytes);
            std::printf("BENCH type=%d in=%d out=%d cols=%d us=%.3f gbps=%.0f bytes=%zu copies=%d rdna=%d what=%s\n",
                        s.type, s.n_in, s.n_out, nc, best * 1e3, bytes / (best * 1e-3) / 1e9, matrix_bytes, copies, rdna, s.what);
            std::fflush(stdout);
        }
        check(cudaFree(dw)); check(cudaFree(dq)); check(cudaFree(dx)); check(cudaFree(dy));
    }
    std::printf("done\n");
    return 0;
}

static int parity() {
    // the RDNA kernels themselves, whatever the environment around the engine says
    setenv("STRATA_RDNA_Q6K", "1", 1);
    setenv("STRATA_RDNA_KQ_ALL", "1", 1);
    cudaStream_t stream; check(cudaStreamCreate(&stream));
    std::mt19937 rng(1911); std::normal_distribution<float> normal(0, 1);
    int checks = 0, mismatches = 0;
    const int types[] = {14, 12, 13, 23}, ins[] = {256, 512, 1024, 2560, 4096, 6144},
              outs[] = {1, 3, 7, 8, 9, 16, 23, 64, 127, 129, 1000, 1024}, ncols_list[] = {2, 3, 4, 5, 6, 7, 8, 9, 12, 16};
    constexpr int max_cols = 16, out2_rows = 8;
    for (int type : types) {
        const size_t bs = size_t(block_bytes(type) * 256);
        for (int n_in : ins) {
            const size_t col_bytes = K::native_q8_1_bytes(n_in, 1);   // column c's activation blocks start at c * col_bytes
            std::vector<float> x(size_t(n_in) * max_cols);
            for (auto& v : x) v = normal(rng);
            auto dx = allocate<float>(x.size());
            auto dq = allocate<uint8_t>(col_bytes * max_cols);
            check(cudaMemcpy(dx, x.data(), x.size() * 4, cudaMemcpyHostToDevice));
            K::native_quantize_q8_1(dx, dq, n_in, max_cols, stream);
            for (int n_out : outs) {
                std::vector<uint8_t> w(size_t(n_out) * (n_in / 256) * bs), w2v(size_t(out2_rows) * (n_in / 256) * bs);
                fill_weights(w, type, rng);
                fill_weights(w2v, type, rng);
                auto dw = allocate<uint8_t>(w.size()), dw2 = allocate<uint8_t>(w2v.size());
                auto dy = allocate<float>(size_t(n_out) * max_cols), dy2 = allocate<float>(size_t(out2_rows) * max_cols);
                check(cudaMemcpy(dw, w.data(), w.size(), cudaMemcpyHostToDevice));
                check(cudaMemcpy(dw2, w2v.data(), w2v.size(), cudaMemcpyHostToDevice));
                auto clear = [&] {
                    check(cudaMemsetAsync(dy, 0, size_t(n_out) * max_cols * 4, stream));
                    check(cudaMemsetAsync(dy2, 0, size_t(out2_rows) * max_cols * 4, stream));
                };
                for (int fused = 0; fused < 2; ++fused) {
                    if (fused && n_out % 8 != 0) continue;   // the fused launch needs n_out % 8 == 0
                    const int n_out2 = fused ? out2_rows : 0;
                    const uint8_t* w2 = fused ? dw2 : nullptr;
                    float* y2 = fused ? dy2 : nullptr;
                    // the reference: every column launched alone
                    std::vector<float> ref(size_t(n_out + n_out2) * max_cols), got(size_t(n_out + n_out2) * max_cols);
                    for (int c = 0; c < max_cols; ++c) {
                        clear();
                        require(rdna_run(type, dw, dq + c * col_bytes, dy, n_in, n_out, 1, stream, w2, y2, n_out2),
                                "rdna kernel refused the single-column launch");
                        check(cudaStreamSynchronize(stream));
                        check(cudaMemcpy(&ref[size_t(c) * n_out], dy, size_t(n_out) * 4, cudaMemcpyDeviceToHost));
                        if (fused) check(cudaMemcpy(&ref[size_t(n_out) * max_cols + size_t(c) * n_out2], dy2, size_t(n_out2) * 4,
                                                    cudaMemcpyDeviceToHost));
                    }
                    auto fetch = [&](float* dst, int ncols) {
                        check(cudaMemcpy(dst, dy, size_t(ncols) * n_out * 4, cudaMemcpyDeviceToHost));
                        if (fused) check(cudaMemcpy(dst + size_t(n_out) * max_cols, dy2, size_t(ncols) * n_out2 * 4,
                                                    cudaMemcpyDeviceToHost));
                    };
                    // the first difference as (column, row), or SIZE_MAX
                    auto compare = [&](const float* g, int ncols) {
                        for (int c = 0; c < ncols; ++c)
                            for (int r = 0; r < n_out + n_out2; ++r) {
                                const size_t at = r < n_out ? size_t(c) * n_out + r
                                                            : size_t(n_out) * max_cols + size_t(c) * n_out2 + (r - n_out);
                                if (std::memcmp(&ref[at], &g[at], 4) != 0) return size_t(c) * (n_out + n_out2) + r;
                            }
                        return SIZE_MAX;
                    };
                    auto run = [&](int ncols) {
                        clear();
                        require(rdna_run(type, dw, dq, dy, n_in, n_out, ncols, stream, w2, y2, n_out2), "rdna kernel refused the launch");
                        check(cudaStreamSynchronize(stream));
                    };
                    for (int ncols : ncols_list) {
                        run(ncols);
                        fetch(got.data(), ncols);
                        size_t bad = compare(got.data(), ncols);
                        int graph = -1;   // -1: not replayed
                        if (ncols == 2 || ncols == 8 || ncols == 16) {   // quantize + projection replayed the way the engine runs a window
                            cudaGraph_t g; cudaGraphExec_t exec;
                            check(cudaStreamBeginCapture(stream, cudaStreamCaptureModeThreadLocal));
                            K::native_quantize_q8_1(dx, dq, n_in, ncols, stream);
                            require(rdna_run(type, dw, dq, dy, n_in, n_out, ncols, stream, w2, y2, n_out2),
                                    "rdna kernel refused the capture");
                            check(cudaStreamEndCapture(stream, &g));
                            check(cudaGraphInstantiate(&exec, g, nullptr, nullptr, 0));
                            graph = 1;
                            for (int it = 0; it < 2; ++it) {
                                clear();
                                check(cudaGraphLaunch(exec, stream)); check(cudaStreamSynchronize(stream));
                                fetch(got.data(), ncols);
                                if (bad == SIZE_MAX) bad = compare(got.data(), ncols);
                                if (bad != SIZE_MAX) graph = 0;
                            }
                            check(cudaGraphExecDestroy(exec)); check(cudaGraphDestroy(g));
                        }
                        ++checks;
                        if (bad != SIZE_MAX) {
                            ++mismatches;
                            const int rows = n_out + n_out2;
                            unsigned rb = 0, gb = 0;
                            std::memcpy(&rb, &ref[bad], 4); std::memcpy(&gb, &got[bad], 4);
                            std::printf("MISMATCH type=%d in=%d out=%d out2=%d cols=%d graph=%d column=%zu row=%d ref=%08x got=%08x\n",
                                        type, n_in, n_out, n_out2, ncols, graph, bad / rows, int(bad % rows), rb, gb);
                        }
                    }
                }
                std::fflush(stdout);
                check(cudaFree(dw)); check(cudaFree(dw2)); check(cudaFree(dy)); check(cudaFree(dy2));
            }
            check(cudaFree(dx)); check(cudaFree(dq));
        }
    }
    std::printf("parity: checks=%d mismatches=%d\n", checks, mismatches);
    return mismatches ? 1 : 0;
}

int main(int argc, char** argv) {
    check(cudaSetDevice(argc > 1 ? std::atoi(argv[1]) : 0));
    if (argc > 2 && std::strcmp(argv[2], "parity") == 0) return parity();
    return bench(argc, argv);
}
