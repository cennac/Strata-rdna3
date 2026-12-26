# Strata-rdna3

This is Cennac's independent RDNA3 optimization repository.

- `dev/0.2.44` integrates upstream v0.2.44, engine 0.1.96, and `main` tracks it: upstream changed only the NemoChonk engine and the version string, so the Qwen4 and Flash-Next sources are byte-identical to v0.2.43; Qwen4 was measured on one card with the single-card templates (the fork keeps its full lead, 238.8 / 317.5 tok/s vs 203.2 / 305.4 for upstream's default on the same card, texts byte-identical to the v0.2.43 build; upstream's own XTX_Q4 code-side edge is the fork's decode fusion trading code for Chinese, see the v0.2.41 record); the dual-card replicas and Flash-Next on two cards were last measured on v0.2.43 (equal to v0.2.41; STRATA_HC_REQ8 works on a layer split again, and with STRATA_PCIE_SIDE=1 the line matches v0.2.34 on Chinese and is about 4% behind on code; on 2026-12-27 the Flash-Next two-card switches passed the 100-item suite (REQ8 off 85, on 86 and 84 on two loads, with STRATA_PCIE_SIDE=1 84, upstream as released 84; defaults unchanged), five further two-card candidates read within the load-to-load spread, and on one card device-side hit planning gains nothing because the CPU expert pool is the bottleneck; see the records); Flash-Next templates pin v0.2.28-rdna3.1; IQ3_S is the recommended daily profile on the dual RX 7900 XTX rig.
- The legacy-20261110 engine 0.1.43 baseline is preserved at the `v0.1.43-rdna3.1` tag. Keep its measurements available for comparisons.
- Compare the same weights, expert-profile seed, prompts, penalties, cache policy, output length, power limits and hardware. Record tokens/s and time to first token for one and two simultaneous requests.
- A request on two GPUs is not a single physical GPU result. Combined throughput must use total tokens divided by batch wall time.
- Keep early EOS, failures and unsuccessful experiments in the evidence. Do not call a capacity setting an actual long-input measurement.
- Check penalty/history handling, rollback and numerical changes before promotion. Speed alone is insufficient.
- API model names contain the model and quantization only. Put version and profile in deployment metadata.
- Keep weights, credentials, machine-specific deployment files, private prompts and logs out of Git. Public examples use placeholders and public benchmark prompts.
- Keep upstream licenses and attribution. Make local changes opt-in where practical.
- Update `rdna3/CHANGELOG.md`, the reproduction instructions and benchmark records with meaningful changes.
- Merge development into `main` only after the measured performance and correctness criteria are met; record the evidence.

Release tags follow the `v<upstream-version>-rdna3.<revision>` format. The first tagged release is v0.1.43-rdna3.1 (legacy engine plus later backports). Keep the upstream engine version separate from the public release version.
