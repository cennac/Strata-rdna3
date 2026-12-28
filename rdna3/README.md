# rdna3

The `main` branch is upstream v0.2.44 (engine 0.1.96) with this repository's
RDNA3 changes. Qwen4-35B-A3B on one RX 7900 XTX is the configuration the rig
serves, and the three single-card Qwen4 templates were measured on this
version. The Flash-Next templates still pin v0.2.28-rdna3.1 (engine 0.1.75.0),
the last version they were measured on, when IQ3_S was the recommended daily
profile on the two-card rig. The v0.2.28 migration, the three-build window
against the serving v0.2.24 binary, the single-card settings and the
single-card template are recorded in the [v0.2.28
benchmark](benchmarks/2026-12-05-v0228-iq3s.md).

Flash-Next on the two-card rig was re-measured on v0.2.41 with the stored
layer-split configuration (split 26, one request). The merged line was 8–10%
behind the v0.2.34 build, most of it because `STRATA_HC_REQ8` had stopped
working on a layer split at the v0.2.38 merge. With the switch working again
and `STRATA_PCIE_SIDE=1`, the v0.2.41 build matches v0.2.34 on Chinese and is
about 4% behind on code, and leads upstream v0.2.41 as released by 47% on
Chinese and 22% on code. The earlier note of a 35% regression compared two
different configurations and is withdrawn. The host no longer has the memory
for the stored two-request configuration, so these are one-request figures; see
the [Flash-Next two-card record](benchmarks/2026-12-25-flash-next-dual-v0241.md).

The v0.2.43 build was measured with the same three columns on one card: it
matches the v0.2.41 and v0.2.42 builds to the byte on every lane and in decode
speed (238.8 / 317.5 tok/s against 203.2 / 305.1 for upstream's default), and
leads the Radiance build the rig serves by 12% on Chinese and 4% on code. The
upstream engine outside the new Hy4.1-Flash directories is byte-identical
between v0.2.42 and v0.2.43. Flash-Next on two cards was measured once more on
this build: `STRATA_HC_REQ8` works on the layer split there too, and the build
reads within the v0.2.41 + REQ8 build's load-to-load spread;
`STRATA_PCIE_SIDE=1` was again the fastest arm (142.6–145.9 / 181.0–189.0 tok/s
against 97.4–100.0 / 141.5–155.6 for upstream v0.2.43 as released). See the
[v0.2.43 record](benchmarks/2026-12-26-qwen4-single-v0243.md).

v0.2.44 changes only the NemoChonk engine and the version string: the sources
of the Qwen4 and Flash-Next paths are byte-identical to v0.2.43, and the one
window run on its build read the same on every lane (238.8 / 317.5 tok/s for
the fork against 203.2 / 305.4 for upstream's default; texts byte-identical to
the v0.2.43 build). See the [v0.2.44
record](benchmarks/2026-12-26-qwen4-single-v0244.md).

The Flash-Next two-card switches passed the 100-item suite on 2026-12-27 (the
v0.2.43 build, one request): `STRATA_HC_REQ8` off reads 85, on 86 and 84 on two
loads, on with `STRATA_PCIE_SIDE=1` 84, and upstream v0.2.43 as released 84, so
two loads of one configuration differ by as much as any two configurations; the
defaults are unchanged. The remaining two-card wait was traced to three flag
spins, and five candidates aimed at them (device-side hit planning, more
hardware queues, copy-stream priority, DMA copies) all read within the spread
of two loads of the same configuration, so REQ8 with `STRATA_PCIE_SIDE=1` stays
the fastest two-card setting. On one card, device-side hit planning changes
nothing (27.1 against 27.5 ms per window): the CPU expert pool is the
bottleneck there. `STRATA_XTX_FUSE` bit 4 must not be set on Flash-Next: with
the mask at 132 the draft is never used and decode halves. See the
[gates record](benchmarks/2026-12-27-flash-next-gates-waits-single.md).

Flash-Next was measured once more on 2026-12-27/28, again on the v0.2.43 build
and with defaults, templates and stored profiles unchanged.
`STRATA_PCIE_SIDE=1` holds up with two concurrent requests on the stored
two-card serving configuration (three windows, six load pairs): single-request
Chinese reads faster in five pairs by 2.8–9.7% and code in all six by
2.9–9.0%; the two-request aggregate reads faster in all six Chinese pairs by
1.7–10.4% and in four code pairs by 5.5–9.2% (the other two level). At a 32K
prompt decode reads 197 against 182–183 tok/s and at 8K the pair straddles;
prefill is the same on both sides (4.1–4.5 s and 8.4 s). On one card the CPU
expert pool is the bottleneck, and three zero-build switches reach it on this
6-core host: the default multi-token rule instead of `STRATA_IQ_MT_MIN=1`
(which costs a lone-row IQ3_S expert 0.64 against 0.46 ms here),
`STRATA_IQ512_FUSED_MAX=4`, and `--pool-workers 6`. Together they read
76.1 / 77.4 tok/s against 70.4–72.1 / 68.9–69.6 for the stored configuration,
and pass the 100-item suite with the same 84 and the same items. The switches
are in no template or stored profile yet. See the
[two-card and CPU-pool record](benchmarks/2026-12-28-flash-next-two-card-concurrency-cpu-pool.md).

The home page numbers of both v0.2.28 builds come from running the public
[template](dual-xxs.template.json) as written: 12 CPU expert workers and
`STRATA_AUX_CPUS=auto`, no CPU list; the v0.2.24 binary of the first column
runs the rig's own serving configuration on two cards. The single-card row
runs the [single-card template](single-xxs.template.json) on all three builds:
the same arguments with a 256 MiB reserve, 20,480 resident K/V positions, an
8-token window and no conversation parking, on a card that does not carry the
vision encoder. `configure.py --gpu N` writes it for one HIP ordinal. The
rig's IQ3_S service has run the v0.2.28 build since 2026-12-06 with its
serving configuration unchanged apart from the executable.

Qwen4-35B-A3B runs on upstream's single-card engine `strata-q4-lite`
(`engine/src/q4lite`), which the Flash-Next optimizations above do not reach.
Upstream's HIP build leaves graphs off, and the speculative window only starts
through a graph, so the released AMD binary never uses the draft layer. The
fork turns the graphs on by default on gfx11 (`STRATA_Q4_GRAPH=0` turns them
off). On one RX 7900 XTX, Balanced tier, the same interleaved window gives
73.10 → 108.05 tok/s (Chinese, one request) and 72.85 → 124.20 (code), with
greedy outputs identical to the release binary. Most of that is the draft
layer; by themselves the graphs are worth about 6% on this card. Setting
`STRATA_Q4_GRAPH=1` on the released binary also starts the draft layer, but
measured about 10% behind a source build with the same variable (the engine
sources are identical; the difference is in the build). Build with
`cmake -S engine/src/q4lite -DQ4LITE_HIP=ON -DQ4LITE_HIP_ARCH=gfx1100`; the
[Qwen4 record](benchmarks/2026-12-05-qwen4-35b-a3b.md) has the measurements
and the run configuration.

The dual-card Qwen4 GGUF path uses the official HIP main engine 0.1.74.
With 22/18 layers and two pipelined MTP groups, K2 measured 97.60 / 145.55
tok/s for Chinese and 106.90 / 166.35 tok/s for Python (one request / two
requests combined). See the [dual-card benchmark](benchmarks/2026-12-06-qwen4-dual-mtp.md)
and its [K2 template](dual-qwen4-k2.template.json).

The better use of two cards for Qwen4 is two data-parallel replicas of the
single-card configuration ([replicas template](dual-qwen4-replicas.template.json):
`"gpu": [0, 1]`, `"replicas": 2`, no layer split, no `HIP_VISIBLE_DEVICES`), one
engine per card with its own CPU cores. On two RX 7900 XTX it measures 226 / 290
tok/s for one request (Chinese / code); with two requests at once each stays at
its single-request speed (227 / 206 and 290 / 321), which is 405 / 575 tok/s
over the batch wall time and 433 / 611 as the sum of the two. Both cards sit at
0% between requests. The v0.2.35 build (engine 0.1.85) measures the same
(405 / 576 over the batch wall time). A layer split makes one request 3% to 5%
slower and only pays on long prompts (both cards' links read the prompt: +50%).
The templates set `GPU_MAX_HW_QUEUES=3` since 2026-12-19: 8 kept the card 100%
busy between requests at the same speed. See the
[two-card record](benchmarks/2026-12-19-two-cards-queues.md) and the two-card
section of the v0.2.35 record below.

The figures on this page were taken with the host's card policy: the PULSE card
capped at 2500 MHz / 272 W, the blower card at 2300 MHz / 231 W. The power cap
does not limit decode: at 2300 MHz the blower card draws about 200 W and runs at
the same speed from 231 to 402 W. The clock limit sets the speed, and at the
same clock the two cards measure the same (Chinese / code, one request): 219.4 /
291.4 at 2300 MHz, 226.6 / 302.5 at 2500, 232.8 / 312.0 at 2700, 238.5 / 320.3
at 2900, with prefill levelling off at 2900. Under two minutes of continuous
generation the blower card's firmware holds the fan at its 4,100 rpm acoustic
target from 2500 MHz up and its junction reaches 95 °C at 2500 MHz, 101 °C at
2700 and 109 °C at 2900; the PULSE card runs 2900 MHz at 2,000 rpm and 96 °C.
Quieter fan settings are honoured by the blower card's 2026-12 VBIOS but do not
keep 2700 MHz cool. See the
[power and clock record](benchmarks/2026-12-20-xtx-power-clock-policy.md).

On one RX 7900 XTX (PULSE card, PCIe 3.0 ×8), the
[single-card DFlash2 template](single-qwen4-dflash2.template.json) as written
on the v0.2.35 build (engine 0.1.85) measures 227.1 / 301.1 tok/s for Chinese
and code (one request, greedy, second round of each load) and 311.2 / 293.3
after 7,891 / 32,587 input tokens, with the prompt read at 5,097 / 5,951
tok/s. It is the same speed as the v0.2.34 build (within 1% on all six lanes,
same window), with identical texts; the earlier records have v0.2.33 level with
v0.2.34. On the v9 bank it scores 79/100 with all
100 answers identical to v0.2.34. Upstream v0.2.35 as released, the same
template and `--vram-reserve-mib 1900`, gives 161.7 / 233.1 / 245.5 / 204.6
(prompt read 3,559 / 4,136). Upstream's change for this card in v0.2.35 is
`STRATA_SPEC_COST=1` by default, a switch the template sets explicitly; on the
stock engine it makes no measurable difference. Most of the stock engine's
deficit on Chinese is residency: on a 24 GB card it keeps 9,080 of the 10,240
experts, because its packed copy of the dense Q8_0 matrices takes 1,275 MiB
more than this fork's in-place packing, which upstream enables on CUDA only,
and with the lowest reserve tested (1200 MiB) it reaches 9,440. Held to the
stock engine's residency, the fork build decodes Chinese at the same speed;
its kernel lead is in the prompt read (+34% to +40%) and in code and
long-prompt decode (+11% to +22%). The
[v0.2.44 record](benchmarks/2026-12-26-qwen4-single-v0244.md) has the three
columns of the current build (equal to v0.2.43's and v0.2.41's); the
[v0.2.41 record](benchmarks/2026-12-24-qwen4-single-v0241.md) has the three
columns, the residency sweep and the stock settings; the
[v0.2.34 record](benchmarks/2026-12-18-qwen4-single-v0234.md) has the decode
time per window and the candidates that did not pay.

The fork also builds this path itself: the main engine with
`-DSTRATA_GEOMETRY=q4_lite -DSTRATA_HIP_Q4_OPT=ON` (engine 0.1.77) is faster than
the released engine, and its gfx11 default table leaves `STRATA_ATTN_LANECELL`
out, which v0.2.29 still enables for this shape. These builds default to the
lossy fast router (`STRATA_Q4_FAST_ROUTER=0` gives reference routing). The
measurements, the run configuration and a known intermittent error at batch
admission (with the default table switched off) are in the
[lane-cell record](benchmarks/2026-12-10-qwen4-dual-lanecell.md); a template of
its own is not published yet.

The `q4_lite` build of the main engine (engine 0.1.77) also runs Qwen4 GGUF
weights on one card with the DFlash2 drafter. On one RX 7900 XTX with
UD-Q4_K_M, every expert resident (10,240 slots, 256 per layer), an 8-token
window at 0.35 confidence, the Flash-Next switch set plus `STRATA_HC_Q8=0`
and `STRATA_GDN_CHUNKED=1`, and a 160k draft vocabulary, the
[single-card DFlash2 template](single-qwen4-dflash2.template.json) run as
written measures 208.65 / 321.05 tok/s for Chinese and code (one request,
greedy, no presence penalty) and 313.35 / 305.0 after 7,891 / 32,587 input
tokens, two loads each. Since 2026-12-14 the template also carries the prompt
and decode switch sets (nine more variables, none of the earlier ones changed);
run as written on the v0.2.30 build (engine 0.1.79) it measures 213.10 / 330.40 and
336.90 / 298.35, with upstream v0.2.30 as released at 128.25 / 177.65 / 165.30 / 160.70
in the same window (the stock engine starts only with `--vram-reserve-mib 1900`).
The prompt switches change the numerics: 80/100 on the v9 bank, where the earlier
template scored 75/100. MTP K2 on the same weights and binary gives
93.1 / 98.2, so this is +124% / +227%. Without the two switches and the
160k vocabulary the same configuration gives 205.0 / 275.7 (242.9 / 236.8).
The 100-item suite scores 79 without the two switches and 75 with them,
against 78 for the MTP K2 reference; 100 items cannot resolve three points.
No engine code changed, and the serving configuration was not switched.
The [single-card DFlash2 record](benchmarks/2026-12-11-qwen4-single-dflash2.md)
has the step-by-step measurements; the main finding is that the experts have
to be fully resident, because the ones that do not fit are computed by the
CPU pool and sit in a few layers. The template's placeholders
(`@ENGINE_DIR@`, `@RUN_DIR@`, `@MODEL_DIR@`, `@PLE_GGUF@`, `@DRAFT_VOCAB@`,
`@DFLASH2_PACK@`, `@ROCM_DIR@`) are not wired into `configure.py` yet.

The previous main version, v0.2.27, uses engine 0.1.74.2. The migration, the
interleaved comparisons against v0.2.24 and v0.2.25 and the stage profile are
recorded in the [v0.2.27 benchmark](benchmarks/2026-12-05-v0227-iq3s.md); the
v0.2.25 migration (engine 0.1.73) in the
[v0.2.25 benchmark](benchmarks/2026-12-04-v0225-iq3s.md).

Paired IQ3_S and IQ4_XS results for v0.2.24 (engine 0.1.72), build targets,
and benchmark settings are in the
[v0.2.24 benchmark record](benchmarks/2026-12-04-v0224-summary.md).

## Earlier development records

`STRATA_PIPE_ADAPT_EVERY=first` is an experimental option for the first code burst after loading. On this rig it raised the first two-request burst by 15.70% across three pairs, with a +0.02% paired change on the later code burst. See the [first-burst benchmark](benchmarks/2026-11-26-v0222-first-batch.md).

The v0.2.22 migration record includes stock and optimized three-load medians, frozen token compatibility and the RAM-reservation check. See the [v0.2.22 benchmark and optimization summary](benchmarks/2026-11-26-v0222-summary.md).

The [first v0.2.21 campaign summary](benchmarks/2026-11-26-v0221-summary.md) records the accepted migration, rejected attempts and runtime restoration.

The [v0.2.21 migration](benchmarks/2026-11-26-v0221-integration.md) preserves all 26 frozen adopted-profile probes. Three-load medians are Chinese single/dual **121.00/184.53 tok/s**, code single/dual **168.90/245.50 tok/s**. Production and main are unchanged; the 0.2.20 lineage below describes the inherited optimizations.

Development records for the dual RX 7900 XTX rig. The goal in [DEVELOPMENT.md](DEVELOPMENT.md)
is to match the production baseline — `main`, v0.1.43-rdna3.1, engine 0.1.43 — in measured
service speed and correctness before merging. Experimental runs use an isolated maintenance
window and verify production restoration afterward.

The profile inherited from dev/0.2.20 is the template below: the earlier optimization set plus the gfx1100 exact
subset, `STRATA_EXPDEC=1` and the RDNA hyper-connection read (`STRATA_GR_RDNA=1`, with `STRATA_GR_FUSED` absent).
The [b477 adoption record](benchmarks/2026-11-24-v0220-grdna-adoption.md) holds the prior three-way numbers:
historical production 0.1.43, pristine v0.2.20 and this profile. Reuse the production and same-version stock
measurements unless their identities or the protocol change, and use paired runs for adoption decisions, not
cross-window rankings.

The [v0.2.20 campaign summary](benchmarks/2026-11-24-v0220-summary.md) lists every screen of this line with its
verdict, including the single-card stock comparison.

Adoption gates so far: the exact subset ([b464](benchmarks/2026-11-23-v0220-exact.md)), `STRATA_EXPDEC`
([b472](benchmarks/2026-11-23-v0220-expdec.md)) and the 9-worker option
([b475](benchmarks/2026-11-23-v0220-pool9.md)) were output-identical to the frozen
[0.1.65 reference](reference-0.1.65.json). The RDNA read changes the summation order and was adopted under a
declared quality review ([b476 diagnostic](benchmarks/2026-11-24-v0220-grdna-diagnostic.md),
[b477](benchmarks/2026-11-24-v0220-grdna-adoption.md)): the control still matches the reference, the candidate
differs only on the raw Chinese greedy probes, sampled and code probes and the objective suite agree, and the
scored texts show no degeneration. Measurements control expert residency with explicit phase-specific cache
budgets; the template leaves sizing to the engine.

## Rig and protocol

- 2x RX 7900 XTX (gfx1100), layer split 26/22, ROCm 10.1; Qwen3.8-Flash-Next GSQ-RCO IQ3_XXS
  weights, fixed expert-profile seed per arm.
- 1024 output tokens, 3 repeats, medians for confirmations; 768 tokens, one repeat for
  screening. Single lane = one request on both GPUs; dual lane = total tokens over the batch
  wall time including TTFT. Greedy, seed 42, presence penalty 1.5, caches disabled.
- Data per round: [benchmarks/](benchmarks/), run plans in [experiments/](experiments/),
  numerical probes and audits in [validation/](validation/). Reproduction entry points:
  [build.py](build.py), [bench.py](bench.py), [dual-xxs.template.json](dual-xxs.template.json),
  [single-xxs.template.json](single-xxs.template.json).
  A day-level wrap-up in Chinese is in [benchmarks/2026-11-19-summary.md](benchmarks/2026-11-19-summary.md).

## Where the numbers stand (same-day, 2026-11-21)

| build | zh single | zh dual | code single | code dual |
|---|---:|---:|---:|---:|
| stock upstream v0.1.62 (same-day, 3 pairs) | 60.3 | 130.5 | 74.5 | 171.5 |
| **dev/0.2.16 adopted combo (same-day, 3 pairs)** | **124.6** | **158.0** | **161.9** | **216.7** |
| production legacy 0.1.43 (live probe, own config) | 139.5 | ~204† | 188.3 | ~269† |

† per-lane decode sums through the live config; not methodology-matched (see the
[same-day record](benchmarks/2026-11-21-legacy-dev-sameday.md)). Production is at its
historical speed — an earlier claim of degradation was a preflight-path error (the
campaign "official" arms had been measuring an upstream 0.1.62 package since 11-18).
Dev trails production by ~11–14% on single lanes; the remaining work is the documented
structural per-window gap.

## Adopted (template revision `shstream-aux-pool12-zero-pcie-exact-expdec-rdnagr`)

1. **Penalty-history pipelining** — `STRATA_HYBRID_PENALTIES=1` + `STRATA_PW_WITH_BATCH=1`
   (round 1; the largest single win over stock v0.2.16).
2. **Local BF16 hyper-connection read** — `STRATA_LAB_RDNA_GR=1`, split-K down and
   partial-folding up, gfx1100-gated (round 1).
3. **Shared expert on its own stream** — `STRATA_SH_STREAM=1` (rounds 15–17: zh single +3.9%,
   zh dual +6.9%, code single +4.5%).
4. **Auxiliary CPU placement** — `STRATA_AUX_CPUS=auto` (rounds 15–17).
5. **CPU expert pool widened** — `--pool-workers` 8 → 12 (rounds 21–22: zh single +5.0%,
   zh dual +3.4%, code flat).
6. **Fixed-zero expert PCIe graph** — `STRATA_LAB_RDNA_ZERO_PCIE_GRAPH=1` in the dual-gfx1100
   template with `--pcie-frac 0`. Three fresh-load pairs improved throughput medians by
   +3.7% / +7.1% / +4.6% / +1.2% in the same workload order. The engine-wide default stays
   off. See the [paired results and validation scope](benchmarks/2026-11-20-zero-pcie-graph.md).
7. **gfx1100 exact subset** - `STRATA_MMVF_ROWS=1`, `STRATA_ATTN_LANECELL=1`, `STRATA_ATTN_MERGE_V2=1`,
   `STRATA_SMALL_UNR=3`, with `STRATA_GFX11_DEFAULTS=0` kept (b464: Chinese dual +6.34% in three pairs,
   reference parity).
8. **Expert gate/up decode kernel** - `STRATA_EXPDEC=1` (b472: Chinese single +2.92%, dual +3.55%,
   reference parity).
9. **RDNA hyper-connection read** - `STRATA_GR_RDNA=1`. Never set `STRATA_GR_FUSED`, not even to 0: the
   upstream port allocates its fusion barrier whenever the variable is present, which aborts the first
   graph capture (b476). Adopted under the quality review after b477: +5.61% / +5.03% / +3.84% / +4.69% in
   the Chinese single/dual, code single/dual order, each faster in three pairs.

## Validated but not enabled by default

Each has numerical probes and measured records; none is a clear win on all four lanes of
this rig, so the default template stays unchanged: HC Q8/A8, exact-order MMVQ, Q5_K output
head, K-quant projection kernels (plus the per-format selector), the 32-column BF16 HC
quantize kernel (`STRATA_LAB_RDNA_GR_Q32`, round 24), the draft-layer HC fusion entry
(`STRATA_QFUSE_HC`, round 25), and the CPU expert-result combine path
(`STRATA_LAB_RDNA_COMBINE_CPU`, rounds 26–27: no overall gain — recovering one legacy path
is not the same as recovering the legacy engine's speed).

The [b475 screen](benchmarks/2026-11-23-v0220-pool9.md) compares 12 and 9 CPU pool workers on that profile:
9 workers keep exact reference parity and gain 2.69% on Chinese dual in all three pairs, at -1.73% on code
dual — an opt-in trade-off, not a uniform win.

## Kept negative results

- `--pool-workers 9` versus 12 on the adopted profile (RDNA read on): output-identical, Chinese single -2.67%; Chinese dual -3.65%; Code single +0.06%; Code dual -2.56% — 12 kept ([b478 record](benchmarks/2026-11-24-v0220-pool9-adapted-b478.md)).
- `--spec-min-p 0.35` versus 0.5 on the adopted profile: more drafts at a lower acceptance rate, Chinese single
  +1.96% and code single -2.51% — not adopted ([b481 record](benchmarks/2026-11-24-v0220-specminp-b481.md)).
- CPU governor `performance` versus `powersave` on the adopted profile: single lanes within 1.8%, dual lanes
  slightly slower — neutral, host left at `powersave` ([b480 record](benchmarks/2026-11-24-v0220-governor-b480.md)).
- `--pool-workers 16` versus 12 on the adopted profile (RDNA read on): output-identical, Chinese single -3.27%; Chinese dual -2.26%; Code single -1.33%; Code dual -0.89% — 12 kept ([b479 record](benchmarks/2026-11-24-v0220-pool16-adapted-b479.md)).
- `--pool-workers 9` versus 12 on the same profile: within 1.7% on code dual, +2.69% Chinese dual — adopted
  only as an opt-in choice ([2026-11-23 record](benchmarks/2026-11-23-v0220-pool9.md)).
- The gfx1100 parallel batch-slot stack (seven switches) on the exact + EXPDEC profile: output-identical, every
  lane within 1.3% — neutral, not adopted; KV streaming keeps one attention launch per row here
  ([2026-11-23 record](benchmarks/2026-11-23-v0220-parallel.md)).
- `STRATA_GDN_SPLIT=1` on the exact + EXPDEC profile: output-identical on the 26-probe reference, but
  Chinese dual -6.70%, code single -2.32%, code dual -2.43% in three pairs — rejected
  ([2026-11-23 record](benchmarks/2026-11-23-v0220-gdnsplit.md)).
- `STRATA_LOOKAHEAD=0` (routing prefetch worker off): Chinese dual +8.03% in every pair but
  code single −2.17% in every pair — not a clear all-lane win, so the look-ahead stays on
  ([2026-11-20 screen](benchmarks/2026-11-20-lookahead-off.md)).
- `STRATA_MTP_HIP_PRIO=1` (draft stream at highest priority): Chinese dual +3.83% in every
  pair, Chinese single −2.63% median, code flat — not adopted on gfx1100
  ([2026-11-20 screen](benchmarks/2026-11-20-mtp-prio.md)).
- `STRATA_LAB_RDNA_POOL_QUEUE=1` (async C through a single-pool SPSC runner): correctness
  bit-exact, throughput −4.8% to −10.4% — the synchronous inline serve model wins; every
  bounded serve-model restructure on this rig has now measured slower
  ([2026-11-21 screen](benchmarks/2026-11-21-pool-queue.md)).
- Legacy fused-A8 HC port: **rejected on measurement** — on the real production binary the
  fusion is worth ~0.3 ms/window on Chinese and nothing on code, below the grid-barrier
  port-risk threshold ([2026-11-21 record](benchmarks/2026-11-21-real-fused-ablation.md); the
  earlier "inconclusive" verdict had tested an upstream package by mistake).
- Local HC Q8 on the zero-PCIe baseline: **rejected** — after root-causing and fixing the
  tier-thread residency-upload deadlock it tripped (`res_put`, now stream-ordered), the
  three-pair confirmation measured −4.5%/−3.8%/−2.4%/+0.2%; the earlier one-load
  Chinese-dual gain did not reproduce
  ([2026-11-21 record](benchmarks/2026-11-21-hc-q8-resolved.md)).

- `STRATA_TSUM=1` aborts the engine at load on gfx1100 (SIGABRT, exit −6). Do not enable
  (round 21).
- CPU pinning (`--pool-cores`) and task-granularity changes (`--pool-tasks 13`): no overall
  gain; session drift between control loads reached 3.3% on zh single, which is why
  single-shot bests are never promoted (round 23).
- `STRATA_CPU_IQ_ALL_EXACT1`: parity-clean but 3–4% slower than `STRATA_IQ_MT_MIN=1` (round 14).
- `STRATA_ADAPT_OVERLAP` (the upstream counterpart of pipelined expert-residency refresh)
  excludes layer-split deployments by design (`generate.cpp:14311`).
- `--pool-workers 16`, `STRATA_COPY_HIP_PRIO`, `STRATA_COLD_OVERLAP=4`, `STRATA_LFUSE`,
  `STRATA_GU_SWIGLU`, draft/queue variants: screened, not adopted.
- 18 environment names inherited from the 0.1.43 production config are inert on engine
  0.1.62 — [validation/2026-11-19-switch-audit.md](validation/2026-11-19-switch-audit.md).

## Correctness notes

- Frozen-condition text checks (serial repeat / pipelined / forced rollback) passed in
  rounds 24 and 27, and failed during one afternoon window even for control configurations
  (rounds 18–20). The root cause of that transient is unknown; passing again does not count
  as a fix, and the check is never used to cherry-pick results.
- The three-question arithmetic smoke test still fails the order-JSON item on every build
  tested, including the production baseline's lineage. No page-quality claims are made.

## Where the remaining gap is (round 13, frozen per-stage profiling)

+1.93 ms/window over the rebuilt baseline on the GDN main stage (zh): ~45% wait chain
(waitB + PCIe group + waitCPU), ~18% hyper-connection read residual, ~24% spread across
compute kernels; copy+combine is faster on dev. Instrumentation disables fused paths, so
these are attribution numbers, not service speed. Next major items named in the day summary:
route publishing, CPU-result publish waits and the HC residual, measured with observation
methods that keep the normal fused paths on.

## Provenance

Source lineage, binary hashes and the blob-level audit of the legacy baseline:
[PROVENANCE.md](PROVENANCE.md). `main` did not change today and remains the serving
baseline; the merge gate in DEVELOPMENT.md is not met yet.
