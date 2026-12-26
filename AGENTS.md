# Strata-rdna3

This is Cennac's independent RDNA3 optimization repository.

- `dev/0.2.43` integrates upstream v0.2.43, engine 0.1.95, and `main` is at v0.2.41 until that branch is merged: Qwen4 was measured on one card with the single-card templates (the fork keeps its full lead, 238.8 / 317.5 tok/s vs 203.2 / 305.1 for upstream's default on the same card, texts byte-identical to the 0.2.42 and 0.2.41 builds; upstream's own XTX_Q4 code-side edge is the fork's decode fusion trading code for Chinese, see the v0.2.41 record) and the dual-card replicas were re-measured (418–433 / 608 two-request aggregate, equal to 0.2.41); the upstream engine outside the new Hy4.1-Flash directories is byte-identical between v0.2.42 and v0.2.43; Flash-Next on two cards was measured with the stored layer-split configuration (STRATA_HC_REQ8 works on a layer split again, and with STRATA_PCIE_SIDE=1 the line matches v0.2.34 on Chinese and is about 4% behind on code; see the records); Flash-Next templates pin v0.2.28-rdna3.1; IQ3_S is the recommended daily profile on the dual RX 7900 XTX rig.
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
