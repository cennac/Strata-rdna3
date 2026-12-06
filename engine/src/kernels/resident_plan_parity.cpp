// src/kernels/resident_plan_parity.cpp - the verify window's device-built expert plan (#783 PR-e: the parallel
// grouping and the prefix scan that replaced thread 0's serial pass) against a host replay of its contract:
// distinct experts in routing order, each with its entries ascending, `ptr[g]` = the expert's slot, counts / start /
// dst / tok / start2 in the host pool's layout.
//
// n = 1..80 entries (a window of up to kVerifyMaxT tokens x 10 experts), ids drawn from pools of 3..512 experts so
// duplicates run from "every entry the same expert" to "all distinct", with and without a slot table (`slot_off`).
// Both modes are run: with a `skip` word (ring when the plan was built, 0 when an expert was not resident - and
// then the plan is untouched) and without one (the all-resident graph: a non-resident expert gives an empty plan and
// sets *plan_err).
// Every word of the plan the host pool would read is compared with memcmp. GPU, synthetic, no model.
#include "strata/core/device_hits_plan.hpp"
#include "strata/kernels/elementwise.hpp"
#include "strata/kernels/verify_kernels.hpp"
#ifdef STRATA_Q4_OPT
#include "strata/kernels/native_router.hpp"
#endif

#include <cuda_runtime.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace k = strata::kernels;

namespace {
void ck(cudaError_t e, const char* w) {
    if (e != cudaSuccess) {
        std::fprintf(stderr, "%s: %s\n", w, cudaGetErrorString(e));
        std::exit(2);
    }
}
}  // namespace

int main() {
    const int K = 10, NE = 512;
    const long long capx = (long long) k::kVerifyMaxT * K;
    const long long ptr_off = ((4 + (capx + 1) + 2 * capx) + 1) & ~1ll;
    const size_t plan_words = (size_t) (ptr_off + 4 * capx + capx + 16);
    std::mt19937 rng(783);
    const long long blob = 1337;
    uint8_t* const cache_base = reinterpret_cast<uint8_t*>(uintptr_t(0x40000000));   // never dereferenced

    int32_t *d_ids, *d_res, *d_plan;
    unsigned long long* d_off;
    uint32_t* d_skip;
    ck(cudaMalloc(&d_ids, 256 * 4), "ids");
    ck(cudaMalloc(&d_res, NE * 4), "res");
    ck(cudaMalloc(&d_off, 1024 * 8), "off");
    ck(cudaMalloc(&d_plan, plan_words * 4), "plan");
    ck(cudaMalloc(&d_skip, 4), "skip");
    uint32_t* d_err = nullptr;
    ck(cudaMalloc(&d_err, 4), "err");

    std::vector<int32_t> res(NE);
    for (int e = 0; e < NE; ++e) res[e] = (e * 37 + 11) % 1000;      // distinct slots, not the identity
    std::vector<unsigned long long> off(1024);
    for (int s = 0; s < 1024; ++s) off[s] = (unsigned long long) s * 4096 + (s % 7) * 64;
    ck(cudaMemcpy(d_res, res.data(), NE * 4, cudaMemcpyHostToDevice), "res");
    ck(cudaMemcpy(d_off, off.data(), 1024 * 8, cudaMemcpyHostToDevice), "off");

    int cases = 0, bad = 0;
    for (int n = 1; n <= 80; ++n) {
        for (int variant = 0; variant < 4; ++variant) {
            const int pool = variant == 0 ? 3 : (variant == 1 ? 12 : (variant == 2 ? 40 : 512));
            std::vector<int32_t> ids(n);
            for (int i = 0; i < n; ++i) ids[i] = (int32_t) ((rng() % pool) * (512 / pool));
            const bool use_off = (n + variant) % 2 == 1;
            ck(cudaMemcpy(d_ids, ids.data(), n * 4, cudaMemcpyHostToDevice), "ids");

            // host replay
            std::vector<int32_t> counts = {0, n, 0}, start, dst(n), tok(n);
            std::vector<unsigned long long> ptr;
            std::vector<int> first_seen;     // group -> expert
            for (int i = 0; i < n; ++i) {
                int g = -1;
                for (size_t q = 0; q < first_seen.size(); ++q)
                    if (first_seen[q] == ids[i]) g = (int) q;
                if (g < 0) { first_seen.push_back(ids[i]); g = (int) first_seen.size() - 1; }
            }
            const int groups = (int) first_seen.size();
            counts[0] = groups;
            start.assign(groups + 1, 0);
            int pos = 0;
            for (int g = 0; g < groups; ++g) {
                start[g] = pos;
                ptr.push_back((unsigned long long) (uintptr_t) cache_base +
                              (use_off ? off[res[first_seen[g]]] : (unsigned long long) res[first_seen[g]] * (unsigned long long) blob));
                for (int i = 0; i < n; ++i)
                    if (ids[i] == first_seen[g]) { dst[pos] = i; tok[pos] = i / K; ++pos; }
            }
            start[groups] = n;

            for (int mode = 0; mode < 2; ++mode) {   // 0: general kernel with a skip word, 1: all resident
                ck(cudaMemset(d_plan, 0xAB, plan_words * 4), "fill");
                ck(cudaMemset(d_skip, 0, 4), "skip0");
                ck(cudaMemset(d_err, 0, 4), "err0");
                k::resident_plan(d_ids, n, K, d_res, NE, cache_base, use_off ? d_off : nullptr, blob, d_plan, capx,
                                 mode == 0 ? d_skip : nullptr, 7u, nullptr, d_err);
                ck(cudaDeviceSynchronize(), "sync");
                std::vector<int32_t> plan(plan_words);
                ck(cudaMemcpy(plan.data(), d_plan, plan_words * 4, cudaMemcpyDeviceToHost), "plan");
                uint32_t skip = 0;
                ck(cudaMemcpy(&skip, d_skip, 4, cudaMemcpyDeviceToHost), "skipr");
                bool ok = mode == 1 || skip == 7u;
                ok = ok && std::memcmp(plan.data(), counts.data(), 3 * 4) == 0;
                ok = ok && std::memcmp(plan.data() + 4, start.data(), (size_t) (groups + 1) * 4) == 0;
                const int32_t* pdst = plan.data() + 4 + capx + 1;
                ok = ok && std::memcmp(pdst, dst.data(), (size_t) n * 4) == 0;
                ok = ok && std::memcmp(pdst + capx, tok.data(), (size_t) n * 4) == 0;
                ok = ok && std::memcmp(plan.data() + ptr_off, ptr.data(), (size_t) groups * 8) == 0;
                ok = ok && plan[(size_t) (ptr_off + 4 * capx)] == n;
                ++cases;
                if (!ok) {
                    std::printf("    *** n=%d pool=%d %s %s: the plan differs from the host replay ***\n", n, pool,
                                use_off ? "slot_off" : "blob", mode ? "all_resident" : "general");
                    ++bad;
                }
            }
        }
    }

    // a routed expert that is not resident: the general kernel leaves the plan alone and zeroes *skip
    {
        std::vector<int32_t> res2 = res;
        res2[5] = -1;
        ck(cudaMemcpy(d_res, res2.data(), NE * 4, cudaMemcpyHostToDevice), "res2");
        const int32_t ids[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        ck(cudaMemcpy(d_ids, ids, sizeof ids, cudaMemcpyHostToDevice), "ids");
        ck(cudaMemset(d_plan, 0xAB, plan_words * 4), "fill");
        const uint32_t seven = 7;
        ck(cudaMemcpy(d_skip, &seven, 4, cudaMemcpyHostToDevice), "skip7");
        k::resident_plan(d_ids, 10, K, d_res, NE, cache_base, nullptr, blob, d_plan, capx, d_skip, 7u, nullptr, d_err);
        ck(cudaDeviceSynchronize(), "sync");
        std::vector<int32_t> plan(plan_words);
        ck(cudaMemcpy(plan.data(), d_plan, plan_words * 4, cudaMemcpyDeviceToHost), "plan");
        uint32_t skip = 99;
        ck(cudaMemcpy(&skip, d_skip, 4, cudaMemcpyDeviceToHost), "skipr");
        bool untouched = true;
        for (int32_t w : plan) untouched = untouched && (uint32_t) w == 0xABABABABu;
        ++cases;
        if (skip != 0 || !untouched) {
            std::printf("    *** a non-resident expert: skip=%u untouched=%d (want 0 / 1) ***\n", skip, (int) untouched);
            ++bad;
        }
    }

    // partial-VRAM resident_hits_plan against strata::core::build_device_hits_plan across 0%, 35%, 75%, 100% residency
    for (int pct : {0, 35, 75, 100}) {
        std::vector<int32_t> res_part(NE, -1);
        for (int e = 0; e < NE; ++e) {
            if (pct == 100 || (pct > 0 && (int) (rng() % 100) < pct)) res_part[e] = res[e];
        }
        ck(cudaMemcpy(d_res, res_part.data(), NE * 4, cudaMemcpyHostToDevice), "res_part");
        for (int n : {1, 10, 37, 80}) {
            std::vector<int32_t> ids(n);
            for (int i = 0; i < n; ++i) ids[i] = (int32_t) (rng() % 32) * 5;
            ck(cudaMemcpy(d_ids, ids.data(), n * 4, cudaMemcpyHostToDevice), "ids_part");
            for (int use_off = 0; use_off < 2; ++use_off) {
                std::vector<int32_t> ref_plan(plan_words, 0);
                strata::core::build_device_hits_plan(ids.data(), n, K, res_part.data(), NE, (uintptr_t) cache_base,
                                                     use_off ? off.data() : nullptr, blob, ref_plan.data(), capx);
                ck(cudaMemset(d_plan, 0xAB, plan_words * 4), "fill_hits");
                k::resident_hits_plan(d_ids, n, K, d_res, NE, cache_base, use_off ? d_off : nullptr, blob, d_plan, capx, nullptr);
                ck(cudaDeviceSynchronize(), "sync_hits");
                std::vector<int32_t> got(plan_words);
                ck(cudaMemcpy(got.data(), d_plan, plan_words * 4, cudaMemcpyDeviceToHost), "got_hits");
                const int groups = ref_plan[0];
                const int entries = ref_plan[1];
                const int32_t* gdst = got.data() + 4 + capx + 1;
                const int32_t* rdst = ref_plan.data() + 4 + capx + 1;
                bool ok = std::memcmp(got.data(), ref_plan.data(), 3 * 4) == 0 &&
                          std::memcmp(got.data() + 4, ref_plan.data() + 4, (size_t) (groups + 1) * 4) == 0 &&
                          std::memcmp(gdst, rdst, (size_t) entries * 4) == 0 &&
                          std::memcmp(gdst + capx, rdst + capx, (size_t) entries * 4) == 0 &&
                          std::memcmp(got.data() + ptr_off, ref_plan.data() + ptr_off, (size_t) groups * 8) == 0 &&
                          got[(size_t) (ptr_off + 4 * capx)] == entries;
                ++cases;
                if (!ok) {
                    std::printf("    *** resident_hits_plan pct=%d n=%d use_off=%d differs ***\n", pct, n, use_off);
                    ++bad;
                }
            }
        }
    }

    // PR 7310: resident_plan(allow_partial = true) (the autonomous window's primary plan) and peer_plan (the second card's own plan) against
    // the host replay of "group only the resident routed experts, first occurrence first" (strata::core::build_device_hits_plan), across
    // 0%, 35%, 75%, 100% residency.  allow_partial still rings `skip` (the window never waits for a host plan); peer_plan writes the
    // compact arrays the peer's grouped kernel reads: dst = 0..entries-1, tok = entry / k, out_row = the entry's row in the host rows.
    {
        int32_t *d_pstart, *d_pcount, *d_pdst, *d_ptok, *d_prow;
        unsigned long long* d_pptr;
        ck(cudaMalloc(&d_pptr, (capx + 1) * 8), "pptr");
        ck(cudaMalloc(&d_pstart, (capx + 2) * 4), "pstart");
        ck(cudaMalloc(&d_pcount, 4 * 4), "pcount");
        ck(cudaMalloc(&d_pdst, (capx + 1) * 4), "pdst");
        ck(cudaMalloc(&d_ptok, (capx + 1) * 4), "ptok");
        ck(cudaMalloc(&d_prow, (capx + 1) * 4), "prow");
        for (int pct : {0, 35, 75, 100}) {
            std::vector<int32_t> res_part(NE, -1);
            for (int e = 0; e < NE; ++e)
                if (pct == 100 || (pct > 0 && (int) (rng() % 100) < pct)) res_part[e] = res[e];
            ck(cudaMemcpy(d_res, res_part.data(), NE * 4, cudaMemcpyHostToDevice), "res_ap");
            for (int n : {1, 10, 37, 80, (int) capx}) {
                if (n > capx) continue;
                std::vector<int32_t> ids(n);
                for (int i = 0; i < n; ++i) ids[i] = (int32_t) (rng() % (pct == 100 ? 512 : 48)) * (pct == 100 ? 1 : 5);
                ck(cudaMemcpy(d_ids, ids.data(), n * 4, cudaMemcpyHostToDevice), "ids_ap");
                for (int use_off = 0; use_off < 2; ++use_off) {
                    std::vector<int32_t> ref_plan(plan_words, 0);
                    strata::core::build_device_hits_plan(ids.data(), n, K, res_part.data(), NE, (uintptr_t) cache_base,
                                                         use_off ? off.data() : nullptr, blob, ref_plan.data(), capx);
                    const int groups = ref_plan[0];
                    const int entries = ref_plan[1];
                    const int32_t* rdst = ref_plan.data() + 4 + capx + 1;
                    // allow_partial
                    ck(cudaMemset(d_plan, 0xAB, plan_words * 4), "fill_ap");
                    ck(cudaMemset(d_skip, 0, 4), "skip_ap");
                    k::resident_plan(d_ids, n, K, d_res, NE, cache_base, use_off ? d_off : nullptr, blob, d_plan, capx, d_skip, 7u, nullptr,
                                     nullptr, true);
                    ck(cudaDeviceSynchronize(), "sync_ap");
                    std::vector<int32_t> got(plan_words);
                    ck(cudaMemcpy(got.data(), d_plan, plan_words * 4, cudaMemcpyDeviceToHost), "got_ap");
                    uint32_t skip = 0;
                    ck(cudaMemcpy(&skip, d_skip, 4, cudaMemcpyDeviceToHost), "skip_ap_r");
                    const int32_t* gdst = got.data() + 4 + capx + 1;
                    bool ok = skip == 7u && std::memcmp(got.data(), ref_plan.data(), 3 * 4) == 0 &&
                              std::memcmp(got.data() + 4, ref_plan.data() + 4, (size_t) (groups + 1) * 4) == 0 &&
                              std::memcmp(gdst, rdst, (size_t) entries * 4) == 0 &&
                              std::memcmp(gdst + capx, rdst + capx, (size_t) entries * 4) == 0 &&
                              std::memcmp(got.data() + ptr_off, ref_plan.data() + ptr_off, (size_t) groups * 8) == 0 &&
                              got[(size_t) (ptr_off + 4 * capx)] == entries;
                    ++cases;
                    if (!ok) {
                        std::printf("    *** resident_plan allow_partial pct=%d n=%d use_off=%d skip=%u differs ***\n", pct, n, use_off, skip);
                        ++bad;
                    }
                    // peer_plan
                    ck(cudaMemset(d_pstart, 0xAB, (capx + 2) * 4), "fill_pp");
                    ck(cudaMemset(d_pdst, 0xAB, (capx + 1) * 4), "fill_pp2");
                    ck(cudaMemset(d_prow, 0xAB, (capx + 1) * 4), "fill_pp3");
                    k::peer_plan(d_ids, n, K, d_res, NE, cache_base, use_off ? d_off : nullptr, blob, d_pptr, d_pstart, d_pcount, d_pdst, d_ptok,
                                 d_prow, nullptr);
                    ck(cudaDeviceSynchronize(), "sync_pp");
                    std::vector<int32_t> pstart(capx + 2), pcount(4), pdst(capx + 1), ptok(capx + 1), prow(capx + 1);
                    std::vector<unsigned long long> pptr(capx + 1);
                    ck(cudaMemcpy(pstart.data(), d_pstart, (capx + 2) * 4, cudaMemcpyDeviceToHost), "pstart_r");
                    ck(cudaMemcpy(pcount.data(), d_pcount, 16, cudaMemcpyDeviceToHost), "pcount_r");
                    ck(cudaMemcpy(pdst.data(), d_pdst, (capx + 1) * 4, cudaMemcpyDeviceToHost), "pdst_r");
                    ck(cudaMemcpy(ptok.data(), d_ptok, (capx + 1) * 4, cudaMemcpyDeviceToHost), "ptok_r");
                    ck(cudaMemcpy(prow.data(), d_prow, (capx + 1) * 4, cudaMemcpyDeviceToHost), "prow_r");
                    ck(cudaMemcpy(pptr.data(), d_pptr, (capx + 1) * 8, cudaMemcpyDeviceToHost), "pptr_r");
                    bool pok = pcount[0] == groups && pcount[1] == entries &&
                               std::memcmp(pstart.data(), ref_plan.data() + 4, (size_t) (groups + 1) * 4) == 0 &&
                               std::memcmp(ptok.data(), rdst + capx, (size_t) entries * 4) == 0 &&
                               std::memcmp(prow.data(), rdst, (size_t) entries * 4) == 0 &&
                               std::memcmp(pptr.data(), ref_plan.data() + ptr_off, (size_t) groups * 8) == 0;
                    for (int i = 0; i < entries; ++i) pok = pok && pdst[i] == i;
                    ++cases;
                    if (!pok) {
                        std::printf("    *** peer_plan pct=%d n=%d use_off=%d (groups %d entries %d, got %d / %d) differs ***\n", pct, n, use_off,
                                    groups, entries, pcount[0], pcount[1]);
                        ++bad;
                    }
                }
            }
        }
    }

#ifdef STRATA_Q4_OPT
    // qwen4-opt (the q4_lite shape): the fused 256 x 8 router + all-resident plan (route_and_plan_256x8, one launch) and the two-launch path
    // of the same device (native_router_topk_logits, then resident_plan: its one-warp kernel up to 32 entries, the block kernel above)
    // against host replays of the plan's contract.  1..8 tokens; logits quantised to 0.25, reduced to three values (many ties) and all
    // equal (nothing but ties); with and without a slot table; and expert 5 given the top logit of every token while it is not resident
    // (both paths leave an empty plan and set *plan_err).  Each case is run 33 times: the fused launch's every repeat must equal its first
    // (a launch whose result depends on timing is a failure even when one of its results is right).  Checked and named separately: the
    // two routers' ids / weights; the fused plan against the replay of the fused ids; the two-launch plan against the replay of the
    // reference ids.  Not taken (STRATA_Q4_ROUTE_PLAN=0, a card without __match_any_sync): said and skipped.
    if (!k::route_and_plan_256x8_supported()) {
        std::printf("route_and_plan_256x8: not taken on this device, skipped\n");
    } else {
        const int K8 = 8, NE8 = 256, REPEATS = 33;
        const long long capx8 = (long long) 8 * K8;
        const long long ptr_off8 = ((4 + (capx8 + 1) + 2 * capx8) + 1) & ~1ll;
        const size_t words8 = (size_t) (ptr_off8 + 4 * capx8 + capx8 + 16);
        int32_t *d_ids8, *d_refids8, *d_plan8, *d_refplan8, *d_res8;
        float *d_logits8, *d_w8, *d_refw8;
        uint32_t* d_err8;
        ck(cudaMalloc(&d_ids8, 64 * 4), "ids8");
        ck(cudaMalloc(&d_refids8, 64 * 4), "refids8");
        ck(cudaMalloc(&d_plan8, words8 * 4), "plan8");
        ck(cudaMalloc(&d_refplan8, words8 * 4), "refplan8");
        ck(cudaMalloc(&d_res8, NE8 * 4), "res8");
        ck(cudaMalloc(&d_logits8, 8 * NE8 * 4), "logits8");
        ck(cudaMalloc(&d_w8, 64 * 4), "w8");
        ck(cudaMalloc(&d_refw8, 64 * 4), "refw8");
        ck(cudaMalloc(&d_err8, 4), "err8");
        cudaStream_t st8 = nullptr;   // the router kernel's launcher refuses a null stream
        ck(cudaStreamCreate(&st8), "stream8");
        std::vector<int32_t> res8(NE8);
        for (int e = 0; e < NE8; ++e) res8[e] = (e * 149 + 7) % 1000;
        // the host replay of the plan (the contract of the first section: distinct experts in routing order, entries ascending)
        std::vector<int32_t> r_counts, r_start, r_dst, r_tok;
        std::vector<unsigned long long> r_ptr;
        auto replay8 = [&](const std::vector<int32_t>& ids, int n, const std::vector<int32_t>& resv, bool use_off) {
            std::vector<int> first_seen;
            for (int i = 0; i < n; ++i) {
                int g = -1;
                for (size_t q = 0; q < first_seen.size(); ++q)
                    if (first_seen[q] == ids[i]) g = (int) q;
                if (g < 0) first_seen.push_back(ids[i]);
            }
            const int groups = (int) first_seen.size();
            r_counts = {groups, n, 0};
            r_start.assign((size_t) groups + 1, 0);
            r_dst.assign((size_t) n, 0);
            r_tok.assign((size_t) n, 0);
            r_ptr.clear();
            int pos = 0;
            for (int g = 0; g < groups; ++g) {
                r_start[(size_t) g] = pos;
                const long long slot = resv[(size_t) first_seen[(size_t) g]];
                r_ptr.push_back((unsigned long long) (uintptr_t) cache_base +
                                (use_off ? off[(size_t) slot] : (unsigned long long) slot * (unsigned long long) blob));
                for (int i = 0; i < n; ++i)
                    if (ids[(size_t) i] == first_seen[(size_t) g]) { r_dst[(size_t) pos] = i; r_tok[(size_t) pos] = i / K8; ++pos; }
            }
            r_start[(size_t) groups] = n;
            return groups;
        };
        // names every word of a plan that differs from the replay (the first few, with both values)
        auto plan_diff = [&](const std::vector<int32_t>& plan, int n) {
            std::string out;
            auto cmp = [&](const char* name, const int32_t* a, const int32_t* b, size_t words) {
                for (size_t i = 0; i < words; ++i) {
                    if (a[i] == b[i]) continue;
                    out += std::string(" ") + name + "[" + std::to_string(i) + "]=" + std::to_string(a[i]) + " (replay " + std::to_string(b[i]) + ")";
                    if (out.size() > 200) break;
                }
            };
            const int groups = r_counts[0];
            if (groups >= 1 && groups <= n) {
                cmp("counts", plan.data(), r_counts.data(), 3);
                cmp("start", plan.data() + 4, r_start.data(), r_start.size());
                cmp("dst", plan.data() + 4 + capx8 + 1, r_dst.data(), (size_t) n);
                cmp("tok", plan.data() + 4 + 2 * capx8 + 1, r_tok.data(), (size_t) n);
                cmp("ptr", plan.data() + ptr_off8, reinterpret_cast<const int32_t*>(r_ptr.data()), r_ptr.size() * 2);
            }
            if (plan[(size_t) (ptr_off8 + 4 * capx8)] != n)
                out += " start2[0]=" + std::to_string(plan[(size_t) (ptr_off8 + 4 * capx8)]) + " (replay " + std::to_string(n) + ")";
            return out;
        };
        int fused_cases = 0, fused_bad = 0, unstable = 0;
        for (int n_tok = 1; n_tok <= 8; ++n_tok) {
            for (int variant = 0; variant < 6; ++variant) {
                std::vector<float> logits((size_t) n_tok * NE8);
                for (float& v : logits) v = 0.25f * (float) ((int) (rng() % 41) - 20);
                if (variant == 2) for (float& v : logits) v = (float) ((int) (rng() % 3) - 1);
                if (variant == 3) for (float& v : logits) v = 1.f;
                const bool use_off = (variant & 1) != 0;
                const bool hole = variant >= 4;   // expert 5: the top logit of every token, and not resident
                if (hole) for (int t = 0; t < n_tok; ++t) logits[(size_t) t * NE8 + 5] = 8.f;
                ck(cudaMemcpy(d_logits8, logits.data(), logits.size() * 4, cudaMemcpyHostToDevice), "logits8");
                std::vector<int32_t> resv = res8;
                if (hole) resv[5] = -1;
                ck(cudaMemcpy(d_res8, resv.data(), NE8 * 4, cudaMemcpyHostToDevice), "resv8");
                const int n = n_tok * K8;
                std::vector<int32_t> ids8(64), plan8(words8), first_ids8, first_plan8;
                std::vector<float> w8(64);
                uint32_t err8 = 0;
                int differ = 0;
                for (int rep = 0; rep < (hole ? 1 : REPEATS); ++rep) {
                    // the fused launch
                    ck(cudaMemset(d_err8, 0, 4), "err8_0");
                    ck(cudaMemset(d_ids8, 0xAB, 64 * 4), "fill_ids8");
                    ck(cudaMemset(d_w8, 0xAB, 64 * 4), "fill_w8");
                    ck(cudaMemset(d_plan8, 0xAB, words8 * 4), "fill_plan8");
                    k::route_and_plan_256x8(d_logits8, d_ids8, d_w8, n_tok, d_res8, cache_base, use_off ? d_off : nullptr, blob, d_plan8, capx8,
                                            st8, d_err8);
                    ck(cudaStreamSynchronize(st8), "sync_fused");
                    ck(cudaMemcpy(ids8.data(), d_ids8, (size_t) n * 4, cudaMemcpyDeviceToHost), "ids8_r");
                    ck(cudaMemcpy(w8.data(), d_w8, (size_t) n * 4, cudaMemcpyDeviceToHost), "w8_r");
                    ck(cudaMemcpy(plan8.data(), d_plan8, words8 * 4, cudaMemcpyDeviceToHost), "plan8_r");
                    ck(cudaMemcpy(&err8, d_err8, 4, cudaMemcpyDeviceToHost), "err8_r");
                    if (rep == 0) {
                        first_ids8 = ids8;
                        first_plan8 = plan8;
                    } else if (ids8 != first_ids8 || plan8 != first_plan8 || err8 != 0) {
                        ++differ;
                    }
                }
                ids8 = first_ids8;
                plan8 = first_plan8;
                // the two-launch path: the router kernel, then the plan kernel on its ids
                std::vector<int32_t> refids8(64), refplan8(words8);
                std::vector<float> refw8(64);
                uint32_t referr8 = 0;
                ck(cudaMemset(d_err8, 0, 4), "ref_err8_0");
                ck(cudaMemset(d_refids8, 0xAB, 64 * 4), "fill_refids8");
                ck(cudaMemset(d_refw8, 0xAB, 64 * 4), "fill_refw8");
                k::native_router_topk_logits(d_logits8, d_refids8, d_refw8, n_tok, st8);
                ck(cudaMemset(d_refplan8, 0xAB, words8 * 4), "fill_refplan8");
                k::resident_plan(d_refids8, n, K8, d_res8, NE8, cache_base, use_off ? d_off : nullptr, blob, d_refplan8, capx8, nullptr, 7u,
                                 st8, d_err8);
                ck(cudaStreamSynchronize(st8), "sync_ref_plan");
                ck(cudaMemcpy(refids8.data(), d_refids8, (size_t) n * 4, cudaMemcpyDeviceToHost), "refids8_r");
                ck(cudaMemcpy(refw8.data(), d_refw8, (size_t) n * 4, cudaMemcpyDeviceToHost), "refw8_r");
                ck(cudaMemcpy(refplan8.data(), d_refplan8, words8 * 4, cudaMemcpyDeviceToHost), "refplan8_r");
                ck(cudaMemcpy(&referr8, d_err8, 4, cudaMemcpyDeviceToHost), "referr8_r");
                std::string why;
                if (hole) {   // every token routes to expert 5: nothing to run
                    if (err8 != 1 || plan8[0] != 0 || plan8[1] != 0 || plan8[2] != 0) why += " fused: not an empty plan with plan_err";
                    if (referr8 != 1 || refplan8[0] != 0 || refplan8[1] != 0 || refplan8[2] != 0) why += " split: not an empty plan with plan_err";
                } else {
                    if (err8 != 0) why += " fused: plan_err set";
                    if (differ != 0) { why += " fused: " + std::to_string(differ) + " of " + std::to_string(REPEATS - 1) + " repeats differ from the first"; ++unstable; }
                    if (std::memcmp(ids8.data(), refids8.data(), (size_t) n * 4) != 0) {
                        why += " ids:";
                        for (int i = 0; i < n; ++i)
                            if (ids8[(size_t) i] != refids8[(size_t) i]) why += " [" + std::to_string(i) + "]" + std::to_string(ids8[(size_t) i]) + "!=" + std::to_string(refids8[(size_t) i]);
                    }
                    if (std::memcmp(w8.data(), refw8.data(), (size_t) n * 4) != 0) why += " weights differ";
                    replay8(ids8, n, resv, use_off);
                    const std::string fused_diff = plan_diff(plan8, n);
                    if (!fused_diff.empty()) why += " fused plan vs replay of fused ids:" + fused_diff;
                    replay8(refids8, n, resv, use_off);
                    if (referr8 != 0) why += " split: plan_err set";
                    const std::string split_diff = plan_diff(refplan8, n);
                    if (!split_diff.empty()) why += " split plan vs replay of reference ids:" + split_diff;
                }
                ++fused_cases;
                if (!why.empty()) {
                    std::printf("    *** route_and_plan_256x8 n_tok=%d variant=%d (err %u / %u):%s ***\n", n_tok, variant, err8, referr8, why.c_str());
                    ++fused_bad;
                }
            }
        }
        std::printf("route_and_plan_256x8: %d cases, %d failures (%d with repeats that differ)\n", fused_cases, fused_bad, unstable);
        cases += fused_cases;
        bad += fused_bad;
        cudaFree(d_ids8); cudaFree(d_refids8); cudaFree(d_plan8); cudaFree(d_refplan8); cudaFree(d_res8); cudaFree(d_logits8);
        cudaFree(d_w8); cudaFree(d_refw8); cudaFree(d_err8);
        ck(cudaStreamDestroy(st8), "stream8 destroy");
    }
#endif

    std::printf("resident_plan: %d cases, %d failures\n", cases, bad);
    if (bad) return 1;
    std::printf("resident_plan_parity OK\n");
    return 0;
}
