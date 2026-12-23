# Strata-rdna3

This is Cennac's independent RDNA3 optimization repository.

- `dev/0.2.40` integrates upstream v0.2.40, engine 0.1.92, and `main` tracks it: Qwen4 was measured on one card with the single-card templates (the fork keeps its full lead, 225.9 / 300.4 tok/s vs 190.3 / 286.2 for upstream's default on the same card, texts byte-identical to the 0.2.35 build) and the dual-card replicas / layer-split / Flash-Next lines were last measured on v0.2.35 or earlier (Flash-Next templates pin v0.2.28-rdna3.1); IQ3_S is the recommended daily profile on the dual RX 7900 XTX rig.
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
