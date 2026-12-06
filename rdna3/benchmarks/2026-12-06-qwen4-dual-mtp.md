# 双 RX 7900 XTX 的 Qwen4 GGUF 流水线 MTP

2026-12-06。Qwen4-35B-A3B UD-Q4_K_XL GGUF，Strata v0.2.26 的官方 HIP RX 7900 主引擎 `strata` 0.1.74。两张 RX 7900 XTX 24 GB，i9-10900T ES，96 GB 内存。双卡按层切分，最多两路并发，每路配置 131072 上下文、int8 KV。独立的 `strata-q4-lite` 与 Balanced 权重的单卡结果另有记录。[单卡 Balanced 基准](2026-12-05-qwen4-35b-a3b.md)

## 短提示

中文约 103 token，代码约 93 token。每档独立加载一次，每项两轮，温度 0、seed 42、关闭思考、无重复惩罚，每请求生成 256 token。单路取引擎解码速度，双路取两个请求输出 token 总数除以整批墙钟时间，包含等待。数值是中位数，单位 tok/s。部分短提示复用了前缀。

首次筛选找到让双路 MTP 生效的组合。22/18 下，用串行批量 MTP 时中文和 Python 的双路合计分别只有 72.70 和 78.90。改为两组流水线、设置 `STRATA_BATCH_SELF_COMMIT=0` 后，日志确认两组均在验证草稿，两项升至 135.35 和 146.65。关闭自提交之前，日志明确提示流水线 MTP 与自提交互斥。

| 首次筛选 | 中文单路 | 中文双路合计 | Python 单路 | Python 双路合计 |
| --- | ---: | ---: | ---: | ---: |
| 20/20，无 Qwen4 草稿层 | 49.35 | 128.70 | 48.75 | 130.20 |
| 22/18，专家常驻，8K 分块 | 47.80 | 131.20 | 48.70 | 130.05 |
| 22/18，MTP K3 | 65.45 | 132.55 | 77.55 | 133.40 |
| 22/18，MTP K3，流水线窗口 | 68.05 | 131.05 | 77.95 | 131.75 |
| 22/18，MTP K3，双组批量，默认自提交 | 85.35 | 131.85 | 97.05 | 129.15 |
| 22/18，串行批量 MTP K3 | 65.40 | 72.70 | 77.45 | 78.90 |
| 22/18，两组流水线 MTP K3 | 85.40 | 135.35 | 97.10 | 146.65 |

第二次同机筛选沿用两组流水线。K2 在两轮中四项都超过同场 K3 基线。

| 两组流水线配置 | 中文单路 | 中文双路合计 | Python 单路 | Python 双路合计 |
| --- | ---: | ---: | ---: | ---: |
| 22/18，K3 基线 | 85.30 | 134.60 | 96.75 | 150.40 |
| **22/18，K2** | **97.60** | **145.55** | **106.90** | **166.35** |
| 22/18，K4 | 83.10 | 126.95 | 92.45 | 134.65 |
| K3，阈值 0.25 | 85.40 | 132.50 | 97.45 | 147.45 |
| 20/20，K3 | 93.65 | 140.95 | 97.25 | 154.60 |
| 24/16，K3 | 97.05 | 134.75 | 99.10 | 146.40 |
| K3，8K 预填充分块 | 85.40 | 135.25 | 97.05 | 147.05 |
| K3，阈值 0.75 | 85.35 | 135.00 | 96.95 | 146.90 |
| **K2 相对 K3** | **+14.4%** | **+8.1%** | **+10.5%** | **+10.6%** |

双路接受数/草稿数，中文由 563/1054 到 528/890，Python 由 620/1046 到 585/844。K2 提议的草稿较少，接受比例提高。短提示 12 个对应响应有 7 个逐字一致。中文和 Python 双路首字中位从 0.315 和 0.220 秒变为 0.360 和 0.260 秒。

## 长输入与质量

每档两轮，每请求输出 256 token。首字按流式客户端计时，预填充与解码取引擎计时。各轮输入均为 0 token 前缀复用。128K 是配置上限，实际测到 32,587 token。

| MTP / 预填充分块 | 7,891 token 首字 (s) | 预填充 (tok/s) | 解码 (tok/s) | 32,587 token 首字 (s) | 预填充 (tok/s) | 解码 (tok/s) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| K3 / 4K | 2.090 | 3822.3 | 82.80 | 6.970 | 4705.6 | 78.45 |
| K2 / 4K | 2.095 | 3817.4 | 96.60 | 6.975 | 4704.5 | 84.80 |
| K3 / 8K | 2.460 | 3242.4 | 82.40 | 7.285 | 4501.6 | 78.15 |

K2 与 K3 的 4 个长输入响应逐字一致。v8 本地客观题抽测 10 题，均为 9/10，答案逐字一致，同一道订单合计题被判错。完整质量题库、采样路径、128K 满长和长输入双路待测。

## 复测

1. 准备 Unsloth 的两个 UD-Q4_K_XL GGUF 分卷和同仓库的 `MTP/mtp-Qwen4-35B-A3B-Q8_0.gguf`。使用 v0.2.26 官方 Control 配套的 Python 和工具。测试中的主引擎 SHA-256 为 `5402ec7881c6279d41e9be15fcc1b3510fe3402b9adf58f2d94199cef4ccaed4`，草稿 GGUF SHA-256 为 `397b01d27efe1fc0f3f53bafb33f9d4f065cb1c22d7e4b5d042823e03b571f89`。[模型文件](https://huggingface.co/unsloth/Qwen4-35B-A3B-GGUF)
2. 在模型目录内按下方命令生成 trunk、pack、专家画像和草稿运行时。将 `CONTROL_DIR` 设为官方 Control 的绝对目录，Python 环境需有配套的 GGUF、NumPy 等打包依赖。保留原分卷，第二卷供 PLE 读取。
3. 复制运行模板，将四个 `@...@` 占位符替换为本机绝对路径。`@ENGINE_DIR@` 是官方 HIP 主引擎与运行库目录，`@CONTROL_DIR@` 是 Control 目录，`@MODEL_DIR@` 是模型目录，`@RUN_DIR@` 是可写目录。按本机 HIP 枚举填写 `gpu`，顺序对应前 22 层和后 18 层。K3 对照只将 `--spec`、`qwen4_mtp_spec` 和 `STRATA_PIPED_MTP` 改为 3。[双卡 K2 模板](../dual-qwen4-k2.template.json)
4. 从 Control 目录运行 `python/bin/python3 -s serve/server.py --engine strata --config /path/to/qwen4-k2.json --offline`。确认日志显示两个流水线组、对应的草稿数和专家全部驻留。
5. 从仓库根目录对每个配置执行两次下方短提示命令，每次用不同输出文件。每次会预热 128 个中文输出 token，随后按中文单路、中文双路、代码单路、代码双路发送。原始运行在每组之间等待 3 秒。取单路行的 `timings.predicted_per_second`、双路的 `aggregate_tps` 及各请求的 `ttft_s`，核对 `length_matched`。长输入可将 Python 提示前加 296 或 1196 行形如 `def record_0(left, right): return (left * 3 + right) % 997` 的函数，编号和乘数逐行递增，每轮更换开头的短标记。以响应中的实际输入和缓存 token 数为准。

```bash
"$CONTROL_DIR/python/bin/python3" -s "$CONTROL_DIR/tools/qwen4_split_gguf.py" \
  --gguf Qwen4-35B-A3B-UD-Q4_K_XL-00001-of-00002.gguf --out trunk40.gguf
"$CONTROL_DIR/python/bin/python3" -s "$CONTROL_DIR/tools/iq_pack.py" \
  --gguf trunk40.gguf --out pack --compat-bf16
PYTHONPATH="$CONTROL_DIR" "$CONTROL_DIR/python/bin/python3" -s -c \
  'from strata_control.qwen4_family import write_uniform_profile; write_uniform_profile("expert-profile-40x256.bin")'
"$CONTROL_DIR/python/bin/python3" -s "$CONTROL_DIR/tools/mtp_qwen4_rt.py" \
  --gguf MTP/mtp-Qwen4-35B-A3B-Q8_0.gguf --out mtp-rt
```

```bash
python rdna3/bench.py --model qwen4-35b-a3b-ud-q4_k_xl \
  --tokens 256 --repeats 1 --presence-penalty 0 --output qwen4-k2-r1.json
```
