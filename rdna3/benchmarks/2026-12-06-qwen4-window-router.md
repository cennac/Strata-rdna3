# Qwen4 双 7900 XTX 的主模型与草稿路由对照

2026-12-06。Strata v0.2.28 RDNA3，按 `q4_lite` 形状编译的 HIP 主引擎 0.1.75.0，Qwen4-35B-A3B UD-Q4_K_XL。双卡 20/20 分层，每路配置 128K，int8 KV，流水线 MTP K2，Q4 草稿投影和输出头。四档采用同一实验二进制和相同提示，测速各两轮，完整 v8 各一次。温度 0，关闭思考，无重复惩罚，部分短提示复用前缀。单路取引擎解码速度，双路取端到端合计吞吐。各请求达到指定输出长度。

| 配置 | 中文单路 256 | Python 单路 256 | 中文单路 1024 | Python 单路 1024 | 中文双路 2×1024 | Python 双路 2×1024 | v8 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 两侧参考路由 | 159.55 | 157.90 | 153.60 | 170.35 | 206.65 | 262.15 | 29/30 |
| 仅草稿侧快速路由 | 160.05 | 157.90 | 155.15 | 170.00 | 205.90 | 262.70 | 29/30 |
| 仅主模型快速路由 | 171.10 | 170.75 | 164.95 | 178.80 | 243.95 | 287.75 | 28/30 |
| 两侧参考路由，成批计算验证窗口 | 165.95 | 165.50 | 160.70 | 178.55 | 218.60 | 279.80 | 29/30 |

单位 tok/s。成批计算验证窗口后，短提示、1024 token 单路，中文快 4.6%，Python 快 4.8%。中文双路两轮 203.6 / 209.7 → 215.5 / 221.7，Python 双路 234.1 / 290.2 → 247.8 / 311.8。四个对应双路样本都更快，仍需更多负载复测波动。

只开启主模型的 256 专家 top-8 快速路由即可复现闭包题错答。草稿侧单独开启对照组的 30 个质量答案均逐字一致，单路性能变化约 1%。成批计算验证窗口保留参考路由顺序，本轮 30 个质量答案及 16 个测速输出均与基线逐字一致。所有 29/30 配置错同一道订单计算题。

双路基线采样中，一段 Python 生成的两个流水线阶段分别约 6.63 和 9.37 ms，第二阶段忙碌约 90%。批量路由对应采样约 6.05 和 8.82 ms。数值为阶段窗口时长，包含阶段内工作。跨卡搬运的独立耗时仍待分离测量。A3B 的激活参数量主要影响每 token 的权重计算，路由、MTP 验证和流水线调度仍随窗口形状和批量大小变化。

`STRATA_Q4_FAST_ROUTER=0` 关闭目标模型快速路由，`STRATA_Q4_FAST_DRAFT_ROUTER=0` 关闭草稿快速路由，草稿开关缺省时沿用主模型的设置。四档都设置 `STRATA_Q4_ROUTE_PLAN=0`。最快的 29/30 档另加 `STRATA_ROUTE_WIN=1`。测试启用了 `STRATA_DECODE_TIMING` 和 `STRATA_P4_TIMING`。保存到 66ops 的候选关闭诊断计时，已通过双卡绑定预检。长输入和非零温度待测。

## 复测

使用 HIP gfx1100 构建主引擎 `strata`，CMake 设置 `STRATA_GEOMETRY=q4_lite`、`STRATA_ENABLE_HIP=ON`、`STRATA_ENABLE_CUDA=OFF`、`CMAKE_HIP_ARCHITECTURES=gfx1100` 和 `STRATA_HIP_Q4_OPT=ON`。本轮使用 ROCm 10.1 和 v0.2.26 的官方 Control。模型与草稿仍按前一版准备。[模型准备与启动步骤](2026-12-06-qwen4-dual-mtp.md)

以双卡 K2 模板为起点，`exe` 指向新构建的主引擎，`lib_dirs` 指向该构建使用的 ROCm 库目录。按本机 HIP 序号填写两张卡，设置 `"layer_split": "20"` 并在 `args` 末尾追加 `"--mtp-q4", "all"`。[双卡 K2 模板](../dual-qwen4-k2.template.json)

将以下设置加入模板的 `env`，作为四档的共同基线。

```json
{
  "STRATA_GFX11_DEFAULTS": "0",
  "STRATA_HIP_WMMA": "1",
  "STRATA_PA_FAST": "1",
  "STRATA_SELECT_WMMA": "1",
  "STRATA_HC_UPMIX": "1",
  "STRATA_PF_DM16": "1",
  "STRATA_PF_P1A": "1",
  "STRATA_PF_P1A_L2": "1",
  "STRATA_DFLASH_WMMA": "1",
  "STRATA_HIP_FAST_DEC": "1",
  "STRATA_PF_PAD": "1",
  "STRATA_PF_FUSED": "1",
  "STRATA_PF_GEMM": "1",
  "STRATA_PF_F16": "2",
  "STRATA_SH_STREAM": "1",
  "STRATA_Q4_ROUTE_PLAN": "0",
  "STRATA_Q4_FAST_ROUTER": "0",
  "STRATA_Q4_FAST_DRAFT_ROUTER": "0",
  "STRATA_DECODE_TIMING": "1",
  "STRATA_P4_TIMING": "1"
}
```

三组对照分别从共同基线将 `STRATA_Q4_FAST_DRAFT_ROUTER`、`STRATA_Q4_FAST_ROUTER` 或 `STRATA_ROUTE_WIN` 设为 `1`。每轮先预热 128 个中文输出 token，依次跑中文单路 256、中文双路各 1024、Python 单路 256、Python 双路各 1024，再跑中文和 Python 单路各 1024。使用同一组公开提示，seed 42。[公开提示与请求参数](../bench.py)
