# 更新记录

## v0.2.44（续二）：Flash-Next 两卡的并发与长提示、单卡 CPU 池的零构建候选（2026-12-28）

- `STRATA_PCIE_SIDE=1` 在并发 2 下站得住（三个窗口、六对加载，存档的两卡服务配置、会话缓存 16 GiB，构建同上一节）：单路中文五对快 2.8–9.7%、一对 −0.3%，代码六对都快 2.9–9.0%；两路合计中文六对都快 1.7–10.4%，代码四对快 5.5–9.2%、两对持平。长提示：32K 的解码 183.0 / 181.9 → 197.3 / 197.1（+7.8 / +8.4%），8K 的一对 −2.0%、一对 +6.5%；8K / 32K 的预填充两边相同（4.10–4.52 秒 / 8.35–8.37 秒）。
- 单卡的瓶颈是 CPU 专家池，这颗 i5-11600KF 上有三处零构建的可拿（微基准 `kq_cpu_bench` / `kq_window_bench`：单线程算力限 5.5–6.2 GB/s，6 线程 30–35 GB/s 到顶；多 token 核每多 1 行多花 54%）：存档环境集里的 `STRATA_IQ_MT_MIN=1` 让 1 行的 IQ3_S 专家 0.46 → 0.64 ms，`STRATA_IQ512_FUSED_MAX=4`（默认关）让 2–3 行的专家快 16–20%，`--pool-workers 6`（存档 8）一个线程一个物理核。
- 交错窗（c3，八次加载）里三样全开中文 76.1、代码 77.4 tok/s，对存档配置的 70.4 / 72.1 与 68.9 / 69.6（+5.5–8.1% / +11.2–12.3%）；按相同的窗口行数比，代码每窗口 27.6–28.3 → 24.7–26.4 ms，省在 CPU 池那一段（10.1–10.6 → 7.5–9.3 ms），中文每窗口省 0–6%、其余是加载之间的漂移。
- 百题门（单卡）：存档配置 84 / 100，去 `STRATA_IQ_MT_MIN` 84 / 100，三样全开 84 / 100，100 题逐题对错相同。这台机器上单卡 Flash-Next 在温度 0 下本来就不逐字复现（存档配置同一加载的两轮也不同），数值变化只能由门判。
- 默认值、模板、本机的档都没动；`STRATA_PCIE_SIDE=1` 进不进两卡档与公开 `dual-xxs` 模板、单卡三样进不进档，另行决定。记录：[2026-12-28-flash-next-two-card-concurrency-cpu-pool.md](benchmarks/2026-12-28-flash-next-two-card-concurrency-cpu-pool.md)。

## v0.2.44（续）：Flash-Next 的百题门、两卡等待的归因、单卡的设备侧出方案（2026-12-27）

- `STRATA_HC_REQ8` 与 `STRATA_PCIE_SIDE=1` 过了百题门（题库 v9，两卡分层、并发 1，`dev/0.2.43` 的 Flash-Next 构建，与 0.2.44 的源码相同）：REQ8 关 85 / 100，开 86 / 100，开（同一配置第二次加载）84 / 100，开加 `STRATA_PCIE_SIDE=1` 84 / 100，上游 v0.2.43 原版 84 / 100。同一配置两次加载自己就差 2 题，各配置之间只差 2–4 道边缘题，13 道题五次全错——无可辨差别。默认值没动。
- 两卡剩余差距的去向查到了：窗口剖面里每窗口 1.17 ms 的 GPU 自旋等的是三处旗标（主机出方案 waitA 0.42、PCIe 拷贝 waitB 0.47、CPU 池的行 waitCPU 0.28 ms）。对着它们试的五个候选（设备侧出方案 `STRATA_VERIFY_DEVICE_HITS=1`、`GPU_MAX_HW_QUEUES=8`、`STRATA_COPY_HIP_PRIO=1`、`--pcie-mode dma` 加高优先级）与 REQ8 + `STRATA_PCIE_SIDE=1` 的差都在同一配置两次加载的漂移里（中文 2–6%、代码 2–5%）；两卡解码是 GPU 瓶颈。REQ8 + `STRATA_PCIE_SIDE=1` 仍是最快的一档，12-25 记录里"代码侧剩下的 4–5%"不再追。
- 单卡（存档的单卡服务配置，涡轮卡，队列 4）：设备侧出方案与基线逐项相同（每窗口 27.1 对 27.5 ms）——单卡的瓶颈是 CPU 专家池（主机每窗口 9.5–9.7 ms），门铃往返只占 0.1 ms。`STRATA_XTX_FUSE=132`（位 128 + 4）让草稿完全用不上、速度减半，Flash-Next 上不能用位 4；位 128 单独无影响。
- HIP 上 `Verifier::init` 建流不看优先级，窗口流与 PCIe 旁路流同为默认优先级（ROCm 按优先级发硬件队列）；只有拷贝流能用 `STRATA_COPY_HIP_PRIO=1` 拿高优先级。
- 记录：[2026-12-27-flash-next-gates-waits-single.md](benchmarks/2026-12-27-flash-next-gates-waits-single.md)。引擎代码与模板都没改。

## v0.2.44：合入上游 v0.2.44（引擎 0.1.96）（2026-12-26）

- 上游只有 7 个提交、73 个文件，全是 NemoChonk（Mistral 5 Nano）在 CUDA / HIP / Intel / Metal 上的优化、版本号与下载修复；引擎里主引擎一行没动，Qwen4 与 Flash-Next 的源码与 0.2.43 逐字节相同。唯一冲突是根 AGENTS.md 的版本号行（保留本仓库版本）；静态三查全过；优化版一次编译通过。`dev/0.2.44` = 6fb21c9e8f。
- 设备校验 15/16，`arch_defaults_test` 的 2 FAIL 与前几轮相同（非回归）。
- 三列（[2026-12-26-qwen4-single-v0244.md](benchmarks/2026-12-26-qwen4-single-v0244.md)）：s44 原版默认 203.2 / 305.4，s44 + `STRATA_XTX_Q4=1` 208.6 / 323.2，本分支（d44）**238.8 / 317.5**——与 d43 同速、同草稿接受数、文本逐字节相同；对上游原版默认中文 +17.5%、代码 +4.0%；对现役 Radiance 2.13.0（当天 209.1 / 296.0）中文 +14%、代码 +7%。
- 双副本、长提示与 Flash-Next 沿用 0.2.43 的读数（源码相同，没有重测）；NemoChonk 不在本仓库范围内，没有量。
- 四个 Qwen4 模板的版本信息改为 v0.2.44、引擎 0.1.96，参数（含融合掩码 435706）不变；Flash-Next 模板仍钉 v0.2.28-rdna3.1。

## v0.2.43：合入上游 v0.2.42–v0.2.43（引擎 0.1.95）（2026-12-26）

- 两次合并各只有根 AGENTS.md 冲突（保留本仓库版本）。`dev/0.2.42` = ad45c66ddd：上游 90 个提交、279 个文件，两边都改过的引擎文件 12 个，补丁存活 0 丢失、上游新增标识符 0 缺失、无重复声明；上游重写了 `native_expert_i8_supported`（Q2_K / Q3_K 的准入分支），本分支没改过它，Q4_K 的准入条件不变。`dev/0.2.43` = dc96f22515：上游 41 个提交、220 个文件，新增 Hy4.1-Flash 引擎，**主引擎一行没动**（Qwen4 与 Flash-Next 的源码在 0.2.42 与 0.2.43 之间逐字节相同）。四份构建（Qwen4 与 Flash-Next 各一份原版、一份优化版）都一次编译通过。
- 上游 0.2.42 中与本卡有关的改动（Linux HIP 的页锁定补集按 AMDGPU TTM 上限封顶、partial 布局借出的专家槽全部归还、verify 的 DFlash2 抽头把关与 `drop_window`、批服务窗口收窄、查窗口的重试策略、cgroup2 解析、可选的 Q3_K / Q2_K 提示专家）对 Qwen4 的速度、草稿接受数与文本都没有可测的影响。
- 设备校验：两份优化版构建各 15/16 过，`arch_defaults_test` 的 2 FAIL 与前两轮相同（非回归）。
- 三列（[2026-12-26-qwen4-single-v0243.md](benchmarks/2026-12-26-qwen4-single-v0243.md)）：s43 原版默认 203.2 / 305.1，s43 + `STRATA_XTX_Q4=1` 208.5 / 323.5，本分支（d43）**238.8 / 317.5**——与 d42、d41 同速、同草稿接受数、四通道文本逐字节相同；对上游原版默认中文 +17.5%、代码 +4.1%；对现役 Radiance 2.13.0（当晚 213.5 / 304.7）中文 +12%、代码 +4%。0.2.42 的同窗四臂是 s42 203.3 / 305.6、d42 238.9 / 317.6。
- 双副本两路合计 418–433 / 608–620，长提示 8K 335.9 / 32K 302.6（预填充 6,251），与 0.2.41 相同，文本逐字相同。
- Flash-Next 两卡分层（同配置、并发 1）：`STRATA_HC_REQ8` 在 0.2.43 构建上照常生效，d43f 132.5 / 131.1 与 167.8 / 184.1 落在参照（0.2.41 + REQ8，两次加载 122–138 / 161–187）的区间里，对上游原版中文 +34%、代码 +18%；`STRATA_PCIE_SIDE=1` 仍最快（145.9 / 142.6 与 181.0 / 189.0），默认值没动。
- 四个 Qwen4 模板的版本信息改为 v0.2.43、引擎 0.1.95，参数（含融合掩码 435706）不变；Flash-Next 模板仍钉 v0.2.28-rdna3.1。

## v0.2.41（续）：Flash-Next 两卡分层的同配置对照，`STRATA_HC_REQ8` 在分层上恢复（2026-12-25）

- 更正：12-23 双卡记录里"Flash-Next 分层在 0.2.40 上回归约 35%"不成立，那三窗装的是单卡服务配置。同窗同配置（split 26、双卡专家档案、并发 1、队列 4，单路）：`dev/0.2.41` 合并现状中文 127.5 / 129.5、代码 164.6 / 173.6，对 0.1.84（135–144 / 179–195）慢 8–10%；上游原版 96.7 / 96.9、144.5 / 151.3（[2026-12-25-flash-next-dual-v0241.md](benchmarks/2026-12-25-flash-next-dual-v0241.md)）。
- `STRATA_HC_REQ8` 在分层上重新生效（299bdd1f6b）：本分支 0.2.34 / 0.2.35 里每一段各自把本段层的超连接投影转成 int8，0.2.38 合并取了上游"只在单卡支持"的守卫，分层上静默退回 BF16 投影并少 293 个专家槽。恢复后同一构建中文 +6–9%、代码 +4–5%，专家缓存与命中率回到 0.1.84 的水平。开关仍是显式开启才生效，不改默认；它改数值，设成默认前要过质量门。
- 剩下的差距按窗口剖面定位在未命中专家的等待（waitB 每窗口 +0.3–0.4 ms、PCIe 专家组 +0.1 ms）。上游 0.2.36 起两个默认关的开关 `STRATA_PCIE_SIDE=1` 与 `STRATA_PCIE_FETCH_OVERLAP=1` 各再快中文 4–5%、代码 2.5–4.5%（两个窗口复现），合起来中文与 0.1.84 持平（+1–2%）、代码 −4–5%；对上游原版中文 +47–50%、代码 +22–24%。默认值没动，Flash-Next 单卡没测。`STRATA_LAB_RDNA_B_DIRECT=1` 与 `STRATA_ZERO_COPY_COMBINE=1` 没有可测的收益。
- 这台机器停掉现役后只剩约 15.6 GiB 可用内存，存档的双卡配置（并发 2、会话缓存 48 GiB）装不下，本轮只有单路数字；两路并发与长提示没测。Flash-Next 模板仍钉 v0.2.28-rdna3.1。

## v0.2.41：合入上游 v0.2.41（引擎 0.1.93）（2026-12-24）

- 上游 80 个提交、242 个文件合入 `dev/0.2.41`；唯一冲突是根 AGENTS.md 的版本号行（保留本仓库版本）。静态把关三查全过（补丁存活 0 丢失、上游新增标识符 0 缺失、无两边各加一遍的重复声明），优化版一次编译通过。与本卡有关的上游改动：统一启动（专家画像预填充一次读盘同时喂 GPU 缓存与 RAM 池：83.5 s / 241 MB/s → 73.5–74.6 s / 270–274 MB/s）、HIP 链接 `-fno-rtlib-add-rpath`、PCIe 探测的链路唤醒、`window_run_slots` 的 need_logits、gfx103x 放行 Q4_K、会话落盘给看门狗上报进度（[2026-12-24-qwen4-single-v0241.md](benchmarks/2026-12-24-qwen4-single-v0241.md)）。
- 设备校验 15/16 过；`arch_defaults_test` 的 2 个断言失败与 0.2.40 相同（上游默认表探测真实 AMD 卡的环境问题），非回归。
- 四臂同窗口：s41 原版默认中文 203.1 / 代码 305.2，s41 + `STRATA_XTX_Q4=1` 208.2 / 323.0，本分支（d41）238.5 / 317.0——与 d40 同速、同草稿接受率、四通道文本逐字相同，0.2.41 对本分支零提升零退步；双副本两路合计 434 / 610、长提示 8K / 32K 与预填充全部与 d40 持平。
- 解码融合消融（新入册）：`STRATA_XTX_FUSE` 位组逐一关闭加细拆——位 16 / 128 是死位（速度文本均无差）；位 32 / 256 是"中文 vs 代码"的取舍本体（中文 +17 / 代码 −37…−63，互相饱和）；C / D / E 逐位等价且 D 双赢。**代码侧对上游的 1.9% 差距全部来自这对融合换中文，不是上游内核更强**。默认掩码 435706 保持（中文优先、已过质量门）；代码优先候选 435674（关位 32：中文 223.7 / 代码 354.4）待质量门。
- 本轮数字跑在驱动默认上限（白金 2930 MHz / 303 W、涡轮 2960 MHz / 257 W）——12-24 的两次重启丢了 12-20 定的限频策略，与 12-23 的表整体差约 6%，跨天不要直接比绝对值；策略未重新套用。
- 四个 Qwen4 模板的版本信息改为 v0.2.41、引擎 0.1.93，参数（含融合掩码 435706）不变。Flash-Next 模板仍钉 v0.2.28-rdna3.1。

## v0.2.40：合入上游 v0.2.36–0.2.40（引擎 0.1.92）（2026-12-23）

- 上游五版（0.2.36 只动 NemoChonk；0.2.37 是 Qwen4 大版本：layer_ar 每层全驻留计划、resident_plan_pcie、零拷贝 combine、kv16、MoE provider、sm60 HFMA2、q8_tc_exact_v2，并把 routhjim xtx 方向收编为默认关的 `STRATA_XTX_Q4=1`；0.2.38 加 Muse-Glimmer；0.2.39 加 DeepSeek-V4.1-Flash-1214；0.2.40 相对 39 只有 1 个提交）合入 `dev/0.2.40`。38 的合入 18 个文件 57 处冲突全手工解，39/40 是 38 的后代、解法全保留；合并遗留由编译暴露并逐个修复（重复定义、include 错位、模板调用、被重构吃掉的声明），清单在合并提交说明里（[2026-12-23-qwen4-single-v0240.md](benchmarks/2026-12-23-qwen4-single-v0240.md)）。
- 设备校验 12 项里 11 项过；`arch_defaults_test` 的 2 个断言失败是上游"设备感知默认表"在插着真实 AMD 卡的测试机上的环境问题（上游 CI 无 AMD 卡故未暴露），非引擎回归，留档不拦截。
- 四臂同配置同探针（[2026-12-23-qwen4-single-v0240.md](benchmarks/2026-12-23-qwen4-single-v0240.md)）：上游 0.2.40 原版默认中文 190.3 / 代码 286.2，原版 + `STRATA_XTX_Q4=1` 196.5 / 305.4；本分支（d40）225.9 / 300.4，与 0.2.35 的现役构建（224.1 / 298.3）同速、同草稿接受率、中文与代码文本逐字相同——0.2.36–0.2.40 的引擎改动对本分支零提升零退步，全部 RDNA3 优化在 0.2.40 上完整保留，中文对原版默认领先约 18%。上游代码侧 305.4 对本分支 300.4 的 1.7% 是内核实现层差异（两边各有一侧更快的内核），留待下一轮内核级对照。
- 四个 Qwen4 模板的版本信息改为 v0.2.40、引擎 0.1.92，参数不变。Flash-Next 模板仍钉在 v0.2.28-rdna3.1。

## v0.2.35：合入上游 v0.2.35（引擎 0.1.85）（2026-12-20）

- 上游 v0.2.35 合入 `dev/0.2.35`。这一版上游改了 385 个文件，几乎全是 NemoChonk，冲突 2 处。优化版在 RX 7900 XTX 上通过全部 16 项设备校验。三列速度、原版的设置、驻留数对解码的影响入记录（[2026-12-20-qwen4-single-v0235.md](benchmarks/2026-12-20-qwen4-single-v0235.md)）。
- 同参数下 0.2.35 优化版与 0.2.34 优化版同速（六路差距 1% 以内），八份文本两轮逐字相同，百题 79 / 100 且 100 条回答逐字相同；现役的 128K 识图配置在 0.2.35 的构建上同样同速、同文本。三个单卡 Qwen4 模板和双卡副本模板的版本信息改为 v0.2.35、引擎 0.1.85，参数不变。2026-12-20 起现役换成 0.2.35 的构建，只改可执行文件与 deployment 信息，配置不动。
- 两张卡的功耗上限与频率上限实测入记录（[2026-12-20-xtx-power-clock-policy.md](benchmarks/2026-12-20-xtx-power-clock-policy.md)）：功耗上限不是瓶颈，频率上限决定速度，同一频率下两张卡同速；更高的频率换来 3%–6%，持续带载的温度和功耗随之上升，现役的显卡策略不改。
- 两张卡上 0.2.35 与 0.2.34 相同：副本模板的两个请求各 227 / 206 与 291 / 322（按批次墙钟合计 405 / 576）；公开单卡配方加 20/20 分层单路 215 / 294、两路合计等于单路、长提示预填充 6,757 / 8,898。原版按同一份分层配方、预留 1900 只跑完第一轮（167 / 245，预填充 6,441 / 8,608），第二轮一开始报 `lending the prompt path its slots failed` 后退出。
- 上游这一版对 7900 XTX 的改动是把 `STRATA_SPEC_COST=1` 改成默认开。这个开关 0.2.34 的代码里就有，模板一直显式开着，所以优化版与"原版 + 公开模板"都没有变化（原版在 0.2.34 与 0.2.35 上同速）；在原版上把它关掉来量，差别在原版两次加载之间的起伏以内。上游新增的自动 K/V 驻留规则在这张卡上不触发。
- 原版为什么落后：24 GiB 的卡上原版只驻留 9080 个专家（上游的稠密 Q8_0 就地打包只在 CUDA 上生效，原版为打包副本多占 1275 MiB），本分支 10240 个全部驻留。把本分支压到相同的驻留数，中文单路两版基本持平；同驻留数下本分支预填充快 34% 到 40%，代码与长提示的解码快 11% 到 22%。原版在 24 GiB 上怎么调预留，中文单路都只比标准设置快 4% 到 5%。
- 驻留数的影响：优化版少驻留 4% 的专家，中文单路从 227 掉到 180；少 11%，掉到 167。`--expert-cache N` 给更小的值在本分支的构建里不起作用（驻留数按预留之外的显存自动定），要压驻留数只能加大预留。

## v0.2.34：合入上游 v0.2.34（引擎 0.1.84）（2026-12-18）

- 上游 v0.2.34 合入 `dev/0.2.34`。这一版上游改了 382 个文件（引擎 124 个），冲突 6 个文件 9 处。优化版在 RX 7900 XTX 上通过全部 16 项设备校验。三列速度、解码时间去向与这一轮否决的候选入记录（benchmarks/2026-12-18-qwen4-single-v0234.md）。
- 2026-12-19 起为现役（引擎 0.1.84 的 dev/0.2.34 构建）。
- 同参数下 0.2.34 优化版与 0.2.33 优化版同速（六路差距 0.5% 以内），八份文本两轮逐字相同。三个单卡 Qwen4 模板的版本信息改为 v0.2.34、引擎 0.1.84，参数不变。
- 上游原版这一版自己快了约 20%（中文 137.9 → 165.2、代码 188.4 → 230.5）；本分支对原版的领先约 37% / 32%。上游的 AMD 新路径只对 gfx1201 与 gfx1151 开放，在 gfx1100 上不生效。
- 试过而不采用的：双槽并发（合计吞吐不变，单条慢 20% 到 45%）、`STRATA_XTX_FUSE` 模板没开的融合位（路径不生效）。
- 实验（`exp/wide-b570`，未合入）：`STRATA_XTX_WIDE=1` 放开单路窗口的上限。实际放宽的是提示查找窗口（DFlash2 固定 7 个草稿）：代码 +13%、8K +2%、中文 −4.6%，且超过 8 行的窗口验证不精确（输出偏离纯贪心）。不采用；差的是让查找窗口按接受情况定长、让超过 8 行的验证与纯贪心逐字相同。
- 2026-12-19：三个单卡 Qwen4 模板的 `GPU_MAX_HW_QUEUES` 从 8 改为 3。8 让显卡在两次请求之间保持 100% 忙（最高频率，约 50 W），上游原版同样；3 下空闲为 0%，解码与预填充不变；4 与不设的 32K 预填充慢 8%。
- 新增双卡副本模板 `dual-qwen4-replicas.template.json`：单卡 DFlash2 配置在两张卡上跑成两个数据并行副本，两个并发请求各自保持单路速度（227 / 206 与 290 / 321），按批次墙钟合计 405 / 575 tok/s（中文 / 代码；两个副本都忙时为速度之和 433 / 611；合计的口径 2026-12-20 更正），单路 227 / 291，两张卡空闲 0%。让一个请求跨两张卡的分层配置单路慢 3% 到 5%，只在长提示的预填充上快 50%；DFlash2 的两路并发在分层下不叠加（合计 215 / 215），MTP K2 分层是 314 / 351（队列 8，空闲满载）。上游在分层 MTP 配方上追近：本分支的领先从 +27% / +48% / +26% / +47% 收到单路 +17% / +19%、两路合计 +6% / 0%。数字见[两张卡的记录](benchmarks/2026-12-19-two-cards-queues.md)。

## v0.2.33：合入上游 v0.2.33（引擎 0.1.83）（2026-12-17）

- 上游 v0.2.33 合入 `dev/0.2.33`。这一版上游改了 150 个文件（引擎 54 个），冲突只有 2 个文件 3 处。优化版在 RX 7900 XTX 上通过全部 16 项设备校验。三列速度与固定文本见[导入记录](benchmarks/2026-12-17-qwen4-single-v0233.md)。
- 同参数下 0.2.33 优化版与 0.2.32 优化版同速（六路解码差异 0.2% 以内，预填充 0.3% 以内），八份自由续写逐字一致。三个单卡 Qwen4 模板的版本信息改为 v0.2.33、引擎 0.1.83，参数不变。
- 超连接 up 投影（`gr_upmix`）在 gfx11 上换成 64 token × 64 列的块，输出逐位相同：内核在 16K 的块上快 13%，32K 提示的预填充快 0.3%。默认从 8192 个 token 起用，`STRATA_HC_UPMIX_D64=0` 回原内核。新增 `hip_prefill_gr_upmix_bench`：比较两种块的校验和，`--ref` 对 FP64 参考核对。
- 上游在所有 HIP 构建上默认打开的批量验证窗路由器（`STRATA_ROUTE_WIN`）对原版值 15% 到 21%；本分支的 Qwen4 路由先走自己的原生路由分支，开关两端同速、同文本。
- DFlash2 `--spec 8`、`--spec 5` 与不带草稿头三者的输出逐字相同；上游把 gfx11 的窗口限在 5 的理由在本分支上没有复现，模板维持 `--spec 8`。
- 试过而没有采用的：LSA 选择器在长提示的第二块上崩溃（精确版慢 4% 且改输出）、KV 主机 DMA、超连接写改成每个 token 一块（逐位相同，慢 8%）、upmix 换块的 token 数（无差别）。32K 预填充的时间线分解在记录里。

## v0.2.32：合入上游 v0.2.32（引擎 0.1.81）（2026-12-16）

- 新增[单卡 Qwen4 识图配置与实测](benchmarks/2026-12-16-qwen4-vision.md)。CPU 编码图片，保留全部专家，视觉模板试用 STRATA_PREFILL_RING=192。
- 新增[128K 单路识图模板](single-qwen4-dflash2-vision-128k.template.json)和[单路、双路实测](benchmarks/2026-12-16-qwen4-128k-pair.md)。单路保留 10240 个专家，显存驻留 32768 个 KV 单元。

- [gfx1100 GDN FP16 实验](benchmarks/2026-12-16-qwen4-gdn.md)适配 #9518。仅显式开启 STRATA_GDN_FUSE 和 STRATA_GDN_CHUNKED 时使用。固定文本解码平均 +0.15%，自由续写变化，保持默认关闭。

- [Qwen4 的 gfx1100 调优表](benchmarks/2026-12-16-qwen4-lt.md)适配 hipBLASLt 100401。带惩罚的两次复测中，重载后首次短代码请求首字均缩短约 120 ms，长提示无明显提速，默认关闭。

- [×16 下对比 0.2.31 和 0.2.32](benchmarks/2026-12-16-x16-31-32.md)。FN 两版 32K 首字均由约 21.5 秒降至 15.3 秒，固定文本解码差异低于 1%。Qwen4 两版 32K 首字均降至约 4.8 秒。

- [Qwen4 ×16 复测](benchmarks/2026-12-16-qwen4-x16-v0232.md)后，单卡模板启用 `STRATA_PARK_ASYNC=1`，切换缓存会话的首字中位数由 81–82 ms 降至 49.73 ms，百题同为 79/100，答案逐字一致。原模板 8K / 32K 预填充较 ×8 时提高约 22% / 13%，解码基本持平。保留 16384 块长。

- 上游 v0.2.32 合入 `dev/0.2.32`。这一版上游改了 232 个引擎文件，合并冲突 19 个文件、101 处，是历次最重的一次；解法是上游的文本加本分支的补丁。优化版在 RX 7900 XTX 上通过全部 16 项设备校验。速度与固定文本重放结果见下，`main` 未变。见[导入记录](benchmarks/2026-12-16-qwen4-single-v0232.md)。
- 合并里三处"行还在、门变了"已处理：上游把本分支的 wave32 IQ2 / IQ3 解码内核收编进默认关的 `STRATA_HIP_WAVE32_KERNELS`（优化版构建显式打开）；上游的融合路由内核在 HIP 上只对 R9700 开放，而它的 w64 内核在 XTX 上结果不确定（`resident_plan_parity` 801 例 25 例失败），RDNA3 卡改回本分支自己的 t1 / m4 / m8 链之后全过；`STRATA_XTX_FUSE` 的 2 号位与上游的新条件并存。
- Qwen4 公开模板删除失效的 `STRATA_PF_COMBINE16`，更新部署元数据。八段固定文本上新版融合平均 +0.21%，改用六行窗口 −3.42%，维持默认关闭融合和八行窗口。Flash-Next 同参数解码较原版快约 10%，32K 首字延迟增加 7.90 秒。

- [FN 历史参数与 PR 复测](benchmarks/2026-12-16-fn-qwen4-pr-v0232.md)中，32K 候选在存在惩罚 1.5 下把首字等待从 21.53 秒缩短至 16.38 秒，百题 86/100，中文双请求吞吐低 4%。Qwen4 五个实验开关的八段重放平均收益均不足 1%。

## v0.2.31：合入上游 v0.2.31（引擎 0.1.80）（2026-12-15）

- 上游 v0.2.31 的引擎只比 v0.2.30 多一行版本号，其余改动都在终端界面、控制应用和文档里。`dev/0.2.31` 与 v0.2.30 的优化版同窗口同速（213.00 / 330.75 / 337.25 / 298.55 tok/s，中文、代码、8K 输入、32K 输入），八份输出逐字相同；原版 v0.2.31 是 129.35 / 178.20 / 164.10 / 167.20。设备校验 16 项全部通过。模板、首页和现役服务都没有变，没有新的公开数字。见[基准记录](benchmarks/2026-12-15-qwen4-single-v0231.md)。
- 解码融合位 A（8、16、32、64）与 B（2、256）进了公开模板：`STRATA_XTX_FUSE=435706`，修订号 `qwen4-single-dflash2-20261216a`。相同文本的强制重放下八段平均快 3.4%，草稿接受数持平；它们改变舍入，自由续写的公开四路是 227.80 / 303.30 / 328.05 / 303.70 tok/s（上一版 212.80 / 336.70 / 314.95 / 311.05，+7.0% / −9.9% / +4.1% / −2.4%，文本的偶然）。百题测评 79/100，上一版 80/100。草稿的置信度截断 0.35 已在最优附近（0.5、0.2、0.1 都不更快）。其余位受路径条件限制，这套配置下不起作用。
- v0.2.31 的三列基准（同窗口，八路，各四次加载）：上游默认启动（Q8 MTP 草稿器）78.60 / 82.25 / 79.65 / 75.20，原版二进制加公开模板的启动参数 126.45 / 177.30 / 172.95 / 160.65，优化版 212.80 / 336.70 / 314.95 / 311.05 tok/s（中文、代码、8K 输入、32K 输入）。优化版对上游默认启动 +172% 到 +313%，对只换二进制的原版 +68% 到 +94%；另四条不同风格的提示在基准记录里。
- 解码窗口的耗时分解（`STRATA_SPEC_TRACE`）：每个窗口的固定开销约 8.5 ms，就是目标模型自己走一步的时间（不带草稿器的纯解码一步 8.6 ms），DFlash2 起草几乎不额外花时间；每多验证一行约 1 ms。推测窗口被引擎限定在最多 8 行，`--spec 12/16/24` 都被压回 8。
- 单卡串行路径的阶段剖面（`STRATA_DECODE_TIMING=1` 加 `STRATA_VERIFY_PROFILE=1`）：一步里读权重的部分（路由专家、输出层、投影）约 3.9 ms，其余约六成是大量小内核，超连接的读写带打点时约 1.9 ms（打点本身让每步慢约两成，数字只说明去向）。
- 筛了解码路径上没开的 `STRATA_XTX_FUSE` 融合位：三组在这套配置下不起作用；能起作用的两组（8、16、32、64 与 2、256）叠加后在相同的文本上六段都更快，平均 +3.7%（+2.4% 到 +5.1%），草稿接受数持平，百题测评 79/100 对 80/100。它们改变舍入，自由续写会走到另一段文本，公开四路的读数是 +7.2% / −9.7% / +2.2% / −2.3%（中文、代码、8K 输入、32K 输入）。没有进模板。
- 比较两个改变数值路径的配置时，自由续写的 tok/s 混着续写内容的偶然性：用引擎的强制重放（`STRATA_DUMP_TOKENS_DIR` 存序列、`STRATA_FOLLOW_DIR` 重放）让两臂输出相同的 token，再比草稿接受数和耗时。
- 一个内核节点约 2.8 微秒（每层加空内核实测），空的也一样；模板里的 RDNA 超连接读关掉后每步慢 1.5 ms，它一直在用。

## v0.2.30：合入上游 v0.2.30（引擎 0.1.79）与 xtx 预填充移植（2026-12-13）

- **公开单卡模板 `single-qwen4-dflash2.template.json` 加上预填充开关集与解码开关集**（新增九个环境变量，原有的一个没动；版本信息改成 v0.2.30、引擎 0.1.79）。模板原样在优化版二进制上是 213.10 / 330.40 / 336.90 / 298.35 tok/s（中文、代码、8K 输入、32K 输入），同窗只换二进制的原版是 128.25 / 177.65 / 165.30 / 160.70；上一版模板（v0.2.29 优化版二进制）是 208.65 / 321.05 / 313.35 / 305.0，在另一个窗口。提示读入 8K 4,326、32K 5,695 tok/s。百题测评 80/100，短提示带工具的 16 个用例没有异常。
- 上游 v0.2.30 原样导入（vendor-0230，源码树与上游标签逐字节一致），与 `exp/xtx-decode-b561` 一起合入 `dev/0.2.30`。冲突两处：`AGENTS.md` 保留本仓库版，`q4_opt.hpp` 保留本仓库的 HIP opt-in 并入上游新的 `STRATA_Q4_ARCH` 开关。本仓库在重叠文件里的补丁行全部保留。
- 合并后补回一处：上游 0.2.30 新增的验证核仍用 `Q8_CODE` 宏，本仓库已把它改成 `q8_code` 模板，自动合并后编译失败；宏按上游原文补回。
- Qwen4-35B-A3B 单卡（UD-Q4_K_M，DFlash2，专家全驻留，公开模板，同窗各两次加载取中位）：上一版 206.30 / 321.50 / 305.05 / 291.60，优化版 206.60 / 321.85 / 306.90 / 291.80 tok/s（中文单路、代码单路、8K 提示、32K 提示），两轮输出逐字相同。原版 v0.2.30 要把 `--vram-reserve-mib` 改成 1900 才肯启动，读数 121.05 / 162.95 / 156.25 / 151.20；带上完整开关集也只有 120.60 / 179.30 / 164.25 / 153.45。见[基准记录](benchmarks/2026-12-13-qwen4-single-v0230.md)。
- 预填充开关集 `x6all`（默认关）：提示读入 8K +27%、32K +53%，8K 解码 +7.1%，其余三路不变；百题测评 80/100，对不带它的 74/100，与 v0.2.29 上的结果相同。
- 设备校验 16 项全部通过。没有改引擎的默认行为，没有换现役服务。
- 解码开关集 `STRATA_XTX_FUSE=402560`（默认关）在优化版上：中文 +1.9%、代码 +2.7%、8K +2.2%、32K +2.5%，输出逐字相同；与预填充开关集叠加后 212.75 / 330.55 / 336.95 / 298.55 tok/s（+2.9% / +2.6% / +9.6% / +2.3%），百题测评两臂都是 80/100。
- 共享专家并入专家的发射（`STRATA_LFUSE=1`，默认关）没有采用：每窗口快 4% 到 6%，但草稿接受率在代码类内容上下降，八条通道里散文类 +6% 到 +7%、代码类 −5% 到 −12%；百题测评 78/100，对 80/100。
- 提示读入的时间分解（`STRATA_TRACE`）：每个提示读完后要回填提示路径借走的专家缓存槽，每槽约 0.36 ms，8K 到 16K 的提示上占读入时间的两成。把分块从 16,384 调小是此消彼长的交易（8K 到 16K 快 4% 到 5%，32K 以上慢 2% 到 7%），模板没有改。
- **公开单卡模板再加 `STRATA_PF_HC_REGION=1`**（默认关）：把超连接读取的暂存区挪进共用的那块区域，16K 分块下少借 794 MiB（21%）的专家槽。提示读入 8K +7.2%、16K +6.9%、32K +4.6%、50K +3.2%（每个提示的固定开销 317 → 255 ms）；四路 tok/s 不变（基准不含读入），八份输出逐字相同，百题测评 80/100。同一个窗口里借出的缓冲区逐块量过：16K 分块约 3.8 GiB，最大的一块是 1 GiB 的专家输出 `Dm`。
- 新 MTP 头（Unsloth 12-08 更新）对旧头：窗口 2 时四路 +6% 到 +9%，窗口 3 时 108.90 / 124.55 / 134.60 / 118.20 tok/s；只有公开模板 DFlash2 的一半左右，不采用。
- 提示读入按长度量了一遍：每个提示约 0.25 到 0.3 秒固定开销，前一个 16K 分块每 token 比之后慢 15% 到 20%；五个提示路径开关（`STRATA_PREFILL_STREAM_MIN`、`STRATA_PREFILL_CPU_SHARE`、`STRATA_EMB_REUSE_ACCOUNT`、`STRATA_KV_STAGE_OWN`、`STRATA_ADAPT_OVERLAP_RESIDENT`）逐个试过都没有作用。
- 短提示带工具的 16 个用例（两臂各一次加载）：没有报错、NaN、非法工具参数或复读。

## Qwen4 单卡：DFlash2 草稿器与专家全驻留（2026-12-11）

- 没有改引擎代码，也没有换现役服务。二进制与 [lane-cell 记录](benchmarks/2026-12-10-qwen4-dual-lanecell.md)里的"v0.2.29 + 本轮"相同（sha256 前 8 位 3645f298），Qwen4-35B-A3B UD-Q4_K_M 在一张 RX 7900 XTX 上，从 MTP K2 换到 DFlash2 草稿器并让专家全部驻留。公开提示、贪心、不带惩罚项、单请求，单位 tok/s（中文 / 代码 / 7,891 个输入 token 之后 / 32,587 个输入 token 之后）：MTP K2 93.1 / 98.2，DFlash2 122.8 / 154.8，再加 Flash-Next 开关集与专家全驻留 205.0 / 275.7 / 242.9 / 236.8，公开模板原样（再加 `STRATA_HC_Q8=0`、`STRATA_GDN_CHUNKED=1` 和 160k 草稿词表）208.65 / 321.05 / 313.35 / 305.0，对 MTP K2 +124% / +227%；32K 输入的预填充 3,737 tok/s。各行不在同一个窗口里测。
- 专家必须全部驻留。不驻留的专家由 CPU 池计算，而且集中在少数层：8,444 个槽（82.4%）时解码命中率只有 83.8%。`--expert-cache 10240 --expert-cache-per-layer` 再加 `--vram-reserve-mib 256` 才放满 10,240 个槽；差最后 40 个槽时中文和代码仍慢 19.5% / 25.0%，因为专家放满之后解码图不再有主机一侧的工作。UD-Q4_K_XL 在单卡上放不满（81.0%），所以这一档用 UD-Q4_K_M。
- 逐个试过的开关里只有两个有用：`STRATA_HC_Q8=0`（超连接投影按 bf16 读，代码 +4.0%、8K 输入 +23.0%、32K 输入 +10.4%，多出 648 MiB 空闲显存）和 `STRATA_GDN_CHUNKED=1`（8K 输入 +25.8%）；同一窗口里连同四个逐位相同的开关一起开，8K 输入 +28.6%、32K 输入 +29.2%。两个开关都改数值路径，所以百题测评在带与不带它们的配置上各跑一遍。`STRATA_PF_HCDOWN`、`STRATA_SELECT_SIMT`、`STRATA_SCORES_THREAD`、`STRATA_DOT_X4` 输出逐位相同、速度持平，不写进模板。
- 草稿头取"前 160,000 个 id"的词表：对自带的 106,299 子集，代码 +11.9%、中文 +3.3%。`--spec 10`、`--spec 12` 与 `--spec 8` 逐位相同；置信度 0.2 和 0.5 都比 0.35 慢，窗口 8、置信度 0.35 不变。
- 百题测评：带 Flash-Next 开关集与全驻留的配置 79/100，公开模板的配置 75/100，同一份权重上的 MTP K2 参照 78/100。100 题分辨不出 ±3 分，模板的两个开关是否带来回退没有被证明。
- 新增公开模板 `single-qwen4-dflash2.template.json`（七个占位符，`configure.py` 还不处理它）。模板内容在另一个窗口里原样加载两次：208.65 / 321.05 / 313.35 / 305.0，控制层拼出的引擎命令行与实测配置逐词相同，四份回复逐字相同。首页"Qwen4-35B-A3B：单张 RX 7900 XTX"一节、RDNA3 notes 和本文件各加一段。[实测与复测](benchmarks/2026-12-11-qwen4-single-dflash2.md)

## Qwen4 双卡：默认表去掉 lane-cell 打分，合入三个上游小件（2026-12-10）

- 移植上游三个 HIP 小件：#9012（`q4_lite` 构建的 int8 KV 解码注意力核不再携带 FP8 分支）、#9013（`STRATA_Q8_INPLACE=1` 在 HIP 上原地打包稠密 Q8_0）、#8795（HIP 的融合预填充放行 Q4_K down 投影）；另带 b554 的两处：`q4_lite` 形状的 gfx11 默认开关表不再带 `STRATA_ATTN_LANECELL`，`route_window_parity` 增加 Qwen4-35B-A3B 的路由形状。
- 默认开关表原样、同窗口三列（双 RX 7900 XTX，UD-Q4_K_XL，20/20 分层，MTP K2）：官方 0.1.74 108.80 / 178.00 / 119.95 / 205.35，v0.2.29 117.00 / 195.40 / 131.20 / 220.55，v0.2.29 + 本轮 148.15 / 288.60 / 165.65 / 320.00 tok/s（中文单路、中文双并发、代码单路、代码双并发）。本轮对 v0.2.29 +26.7% / +47.7% / +26.3% / +47.5%，四路都是 4/4，另一个窗口结论相同。
- 增益全部来自默认表去掉 `STRATA_ATTN_LANECELL`。开着它的 v0.2.29 在同一窗口里比关掉它的本轮慢 20.4% / 30.3% / 20.4% / 31.0%；#9012 之后开着与关掉持平（+0.3% / −1.8% / +0.8% / −3.1%）。反汇编 gfx1100 设备码，lane-cell 内核从 7,300 条指令降到 2,143 条；ROCm 10.1 上两个构建都没有寄存器溢出，慢在代码量。已经关掉它的配置里本轮没有速度差别（+0.1% / +0.3% / +0.5% / 0.0%，8K 与 32K 上下文解码 +0.1% / +0.5%），单路贪心输出与 v0.2.29 逐字相同。
- #9013 默认关。开着时与默认表的打包副本等价：34 份单路输出逐字相同，速度持平，每卡省 637.5 MiB。#8795 只对 down 投影里有 Q4_K 的包有用，UD-Q4_K_XL 不受影响；上游单测 `Q4_K + Q4_K` 在本轮构建上通过（对 int8 模型 rel RMS 5.4e-06）。
- Flash-Next 形状不受影响：四个涉及的编译单元的 gfx1100 设备码逐字节相同，适用的校验全部通过，服务配置下同窗口对照同一水平（127.50 / 175.90 / 160.95 / 236.50 对 128.85 / 181.70 / 159.20 / 232.30 tok/s）。
- 三个候选部署配置同窗口（同一个二进制）：默认开关表原样 147.85 / 289.35 / 165.55 / 323.70，默认开关表 + 参考路由 145.00 / 274.60 / 157.90 / 313.25（−1.8% / −5.1% / −4.5% / −3.2%，四路都是 0/6），关掉默认表的部署集 + 槽开关 + `STRATA_Q8_INPLACE=1` 155.15 / 281.30 / 173.00 / 324.65（单路 +4.8% / +4.5%，各 6/6；双并发同一水平）。三个配置的单路输出互不相同。
- 已知问题（与本轮无关）：`STRATA_GFX11_DEFAULTS=0` 的环境集里，双并发的第二个请求做批量准入时间歇性报 `illegal memory access`（37 次加载 5 次，v0.2.29、本轮与去掉 #9012 的构建都出现过）；默认开关表生效的 36 次加载没有出现过。[实测与复测](benchmarks/2026-12-10-qwen4-dual-lanecell.md)

## v0.2.29 RDNA3 迁移：引擎 0.1.77、IQ2 分段网格适配与质量门（2026-12-09）

- 导入上游 v0.2.29（引擎 0.1.77），保留 0.2.24 以来的全部 RDNA3 改动：wave32 HIP 的 IQ 去量化分支、Qwen4 的 gfx11 默认开图、Q4 HIP 编译期 opt-in 与主模型/草稿路由分离、COMBINE_CPU、PLE 窗口化提示、固定零拷贝图与 pinned 惩罚历史。13 个文件 34 个冲突块逐一解决，补丁存活核对无意外丢失。
- 上游把 down 核的 IQ2 网格装载改写为分段 u32 staging，并让 down 核对 IQ2 类型也走 staged：合并时表尺寸曾留在旧值（写越界）、HIP 的 `Split<>::load` 指针取了上游的 staged 置空写法而解引用空指针——两处都修复。本仓库 wave32 HIP 的 IQ2 读取径直走全局 LUT，不看 `STAGE_GRID`（与 gate-up 核一致，b543 实测路径）；上游的分段布局与 CUDA 读法原样保留。
- 上游把 HIP 的 Q4_OPT 运行时门改成只认 STRATA_RDNA23 卡（卡匹配明确排除 7900 XTX）：本仓库保留编译期 opt-in `-DSTRATA_HIP_Q4_OPT=ON` 与 env 门控，双卡 Qwen4 的 b554 收益不受影响；rdna23 卡与 Strix Halo 分支原样并入。
- 上游新增内容照常并入：空答案修复（GSQ-RCO IQ3_S 百题空答案 6 → 0）、MtpPick 融合选择（CUDA）、DFlash2 tree 验证、PDL 触发/等待、SH9 共享专家折叠、Qwen4 新 MTP 草稿层。`STRATA_RDNA23` 优化总开关保持默认关闭（其卡匹配不含 XTX，本机两卡都会被拒）。
- 同窗口三列（IQ3_S，服务配置，每臂独立加载两次、每次两轮，取四轮中位）：上一版 b553 125.75 / 175.90 / 160.65 / 232.00，v0.2.29 优化版 124.60 / 179.10 / 160.30 / 233.50 tok/s——同一速度水平；另一个把优化版排在最热时段的窗口里中位 −0.6% 到 −3.5%，两窗合并结论持平。公开模板方法学的三列见 README。
- 质量门 v9 百题：优化版 86/100，现役 b553 参照 84/100，零回退，多过第 3、54 题（答案格式鲁棒性，与上游空答案修复的方向一致）；题库期间中位吞吐 139.8 对 137.5 tok/s。

## Qwen4 分离主模型和草稿路由（2026-12-06）

- 新增 `STRATA_Q4_FAST_DRAFT_ROUTER` 单独控制 MTP 草稿快速路由。双卡对照中，闭包题错答只在启用主模型快速路由时复现。参考路由加 `STRATA_ROUTE_WIN=1` 保持 v8 29/30，同场 1024 token 单路中文 153.60 → 160.70、Python 170.35 → 178.55 tok/s。[实测与复测](benchmarks/2026-12-06-qwen4-window-router.md)

## Qwen4 GGUF 双卡快速路由对照（2026-12-06）

- 新增 `STRATA_Q4_FAST_ROUTER=0`，用于单独关闭 256 专家 top-8 快速路由。双 RX 7900 XTX 同二进制复测，关闭快速路由及融合专家计划时 v8 为 29/30，开启两项时为 28/30。[实测与复测](benchmarks/2026-12-06-qwen4-fast-router-ab.md)

## Qwen4-35B-A3B GGUF：双 RX 7900 XTX 流水线 MTP K2（2026-12-06）

- 使用 v0.2.26 官方 HIP 主引擎 0.1.74，22/18 分层、专家常驻、Qwen4 Q8 MTP。关闭批量自提交后，两组流水线草稿验证生效。
- 同场复测 K3 → K2，中文单路 85.30 → 97.60、双路合计 134.60 → 145.55，Python 单路 96.75 → 106.90、双路合计 150.40 → 166.35 tok/s。约 32K 单路输入首字约 6.97 秒，解码 78.45 → 84.80 tok/s。客观题抽测两者均为 9/10。[实测与复测步骤](benchmarks/2026-12-06-qwen4-dual-mtp.md)

## v0.2.28 RDNA3 迁移、单卡模板与 IQ3_S 基准（2026-12-05）

- 导入上游 v0.2.28（引擎 0.1.75.0），保留 0.2.24 以来的 RDNA3 DPP 归约、零 LDS MMVQ 和 AVX2 多 token 专家核优化。合并一个冲突文件（`engine/src/kernels/cuda/iq_kernels.cu`），RDNA3 补丁逐行核对无丢失。上游从 v0.2.27 到 v0.2.28 没有改 HIP 主引擎的解码路径。
- 双 RX 7900 XTX、IQ3_S，同一窗口六次加载：上一版 0.2.24 b547f 二进制 127.45 / 179.95 / 159.20 / 230.10，0.2.28 原版 56.05 / 109.15 / 67.75 / 106.90，0.2.28 RDNA3 优化版 126.45 / 179.65 / 159.05 / 238.30 tok/s（中文单路、中文双并发、代码单路、代码双并发）；优化版比原版快 65%–135%，对上一版二进制逐轮配对 −0.2% / +0.2% / −0.6% / +2.6%。双卡各通过 7 组逐位校验，CPU 惩罚窗口测试通过。双卡分层 25/23、24/24 对 26/22 没有一致的差别，保持 26/22。
- 新增公开单卡模板 `rdna3/single-xxs.template.json`（`configure.py --gpu N` 选卡）：8 token 窗口、20,480 个驻留 K/V 位置、预留 256 MiB、关闭会话驻留、卡上不放视觉编码器。一张 24 GB 的卡只放得下约 9,600 个专家（共 24,576 个），解码命中率约 93%，其余由 CPU 专家池计算，这是单卡慢的主要原因。
- 单张 RX 7900 XTX、同一窗口：上一版 73.90 / 72.45 / 78.35 / 84.75，原版 63.35 / 61.90 / 67.85 / 70.15，优化版 73.20 / 74.75 / 79.10 / 88.00 tok/s；优化版比原版快 16%–23%（四路都是 4/4），与上一版是同一水平（−0.6% 到 +2.9%）。预留 256 MiB 对 512 MiB 逐轮配对快 8%–16%（四路都是 4/4），模板因此取 256。专家池线程 16、18，自适应换入 96，PCIe 分流和引擎原生单卡路径都比单卡设置慢。
- 质量：IQ3_S 百题测评 84/100，上一版 b547f 85/100，逐题比对只有第 42 题不同，推理、数学、指令、中文四类逐题一致。测试机的 IQ3_S 服务已换到这一版（服务配置只换了可执行文件和部署元数据），同一服务配置下新旧二进制同窗口配对 +1.2% / −1.7% / +1.9% / +3.3%。IQ4_XS 档这一版没有测。[基准与复测步骤](benchmarks/2026-12-05-v0228-iq3s.md)

## Qwen4-35B-A3B：RDNA3 上默认开图，单卡单请求快 47%–70%（2026-12-05）

- 上游的独立单卡引擎 `strata-q4-lite` 在 HIP 构建里默认关闭图，而推测解码的验证窗口只能通过图启动，官方 AMD 发行版因此加载了草稿层却从不使用。本仓库在 gfx11 上默认开图（`STRATA_Q4_GRAPH=0` 关闭），其它 HIP 目标保持上游的默认。
- 单张 RX 7900 XTX、官方 Balanced 档，同一窗口里官方发行版与本仓库各独立加载两次、每次两轮：中文单路 73.10 → 108.05，代码单路 72.85 → 124.20，中文双并发 72.75 → 102.55，代码双并发 73.20 → 124.15 tok/s；同一轮配对 +47.4%、+70.1%、+42.0%、+71.0%，各 4/4。贪心输出与官方发行版逐字相同。
- 改动之前，本仓库在这个引擎上与上游同速：与 v0.2.27 源码自建相差不到 0.3%，源码自建比官方发行版快 1.6%–1.8%。上游从 v0.2.26 到 v0.2.27 在 `engine/` 下只改了版本号，官方 0.1.74 发行版与 0.1.74.2 的源码相同，差别在构建。
- 增益的拆分：不带草稿层时开图本身快 5.9% / 5.6%，在图之上草稿层再快 35.0% / 56.4%（中文单路 / 代码单路）。只给官方发行版设 `STRATA_Q4_GRAPH=1` 而不重新编译，草稿层也会工作，但比同样开图的源码构建慢 9.5% / 9.8%（0/2）。[基准与复测步骤](benchmarks/2026-12-05-qwen4-35b-a3b.md)

## 首页速度表改为按公开模板原样运行（2026-12-05）

- 首页三列改为同一窗口里按公开模板原样运行的结果（专家池 12 个线程、辅助线程由引擎自动放置，不绑定 CPU）：现役 127.00 / 180.85 / 159.40 / 231.55，原版 56.85 / 106.00 / 67.10 / 104.60，优化版 127.75 / 181.35 / 162.65 / 239.65 tok/s，优化版比原版快 71%–142%，对现役 +0.6% / +0.3% / +2.0% / +3.5%。
- 同窗口五种运行配置对比：辅助线程固定在 CPU 9、19 与自动放置没有差别；专家池 8 个线程改 12 个，代码单路与代码双并发四轮全部更快（+3.4%、+5.7%）；卡序没有一致方向的差别。模板原样对本机服务配置 +0.5% / +1.1% / +4.7% / +6.6%。
- 不写 `--pool-workers` 时引擎在本机选 9 个线程：相对 12 个，单请求慢 1%–3%，双并发快 2% 左右，模板保留 12。模板的部署字段更新为 v0.2.27（引擎 0.1.74.2）。[基准记录](benchmarks/2026-12-05-v0227-iq3s.md)
- 首页补上"单物理卡"一行：同一模板掩蔽到一张卡（会话驻留按引擎要求关闭），同窗口交错测得原版 54.70 / 53.25 / 56.95 / 57.40，优化版 57.95 / 57.50 / 61.60 / 62.80 tok/s（中文单、中文双、代码单、代码双），逐轮配对优化版 +5.9% 到 +9.4%。一张卡放不下双卡的专家缓存，数字普遍低于双卡；现役二进制的单卡未测。测试机器一节写明 CPU 为 i9-10900T ES（工程样品，系统不报型号）。

## v0.2.27 RDNA3 迁移与 IQ3_S 基准（2026-12-05）

- 导入上游 v0.2.26 / v0.2.27（引擎 0.1.74.2），保留 0.2.24 的 RDNA3 DPP 归约、零 LDS MMVQ 和 AVX2 专家核。合并四个冲突文件，RDNA3 补丁逐行核对无丢失。上游新增的超连接读取自检在两张卡上都通过；该自检不一致时会在日志里提示并关闭 RDNA 读。
- 双 RX 7900 XTX 上，三组交错加载里迁移版的单请求吞吐较现役 0.2.24 b547f 为 +0.25% 与 +0.09%（各胜 3/6），双并发为 −1.33% 与 −0.86%（各胜 1/6）；较 0.2.27 原版快 64%–136%。双卡各通过 7 组校验，稠密投影各 4,080 项无失配。现役不换到本版本。
- 与 v0.2.25 RDNA3 同窗口三组交错：中文单路快 2.76%（六轮胜 5），其余三项在噪声内（+0.28%、−1.03%、+3.09%）；六轮合计中位数为 +2.5%、+1.0%、+0.5%、+1.7%。0.2.27 较 v0.2.25 没有一项变慢，现役二进制、0.2.25、0.2.27 属于同一速度水平。
- 逐阶段剖面：每窗口两张卡的超连接读取合计约 3.6 ms，等待主机约 2.3 ms，验证器之外另有约 3 ms。本轮未采纳新的优化，IQ4_XS 档未测。[基准与复测步骤](benchmarks/2026-12-05-v0227-iq3s.md)

## v0.2.25 双卡分层复测（2026-12-04）

- IQ3_S 将双卡分层从 26/22 改为 27/21。两对交错测试中，第二轮中文双并发快 1.9%，中文单路、代码单路和代码双并发分别慢 2.7%、4.1% 和 1.4%。默认配置继续使用 26/22。[实测记录](benchmarks/2026-12-04-v0225-layer-split.md)

## v0.2.25 RDNA3 迁移与 IQ3_S 基准（2026-12-04）

- 导入上游 v0.2.25 / 引擎 0.1.73，保留 0.2.24 的 RDNA3 DPP、零 LDS MMVQ 和 AVX2 专家核优化。
- 双 RX 7900 XTX 上，迁移版四项吞吐较同窗口现役 0.2.24 变化 −1.3% 至 +0.6%，较 0.2.25 原版提升 64%–120%。双卡各通过 7 组校验，CPU 惩罚窗口测试通过 18 项。
- 首批并发专家刷新实验的第一轮中文双并发从 188.6 降至 185.4 tok/s，常规配置继续使用默认刷新策略。[基准与复测步骤](benchmarks/2026-12-04-v0225-iq3s.md)

## v0.2.24 b545 / b547 RDNA3 优化（2026-12-04）

- 主分支采用 v0.2.24 / 引擎 0.1.72 源码，双 RX 7900 XTX 的日用量化推荐 IQ3_S。0.1.43 完整基线保存在 `v0.1.43-rdna3.1` 标签。
- 迁移至上游 v0.2.24（引擎 0.1.72）。双 RX 7900 XTX 上，b545 的四类负载在两档量化中较上游原版快 56%–130%。主要改动为 DPP 归约、扩展零 LDS MMVQ 的形状覆盖，以及 AVX2 多 token Q5_0 / Q2_0 下投影。
- b547 修复 gfx1100 上 Q6_K / IQ4_XS 两列解码核的编译器调度退化。相关核耗时降低约 29%–53%，双卡逐位校验通过，端到端吞吐与 b545 基本持平。
- b547 第二轮复测中，IQ4_XS 较 v0.2.23 b526 快 7.6%–24.0%，两轮共 24/24 胜出，质量测评 28/30。IQ3_S 较 0.1.43 的单请求快 2.9%–7.0%，双并发合计低 0.7%–5.9%，首路首字延迟降至 0.22–0.24 秒。IQ3_S 百题成绩 b547 为 85/100，b545 为 83/100，现役 0.1.43 为 86/100。
- 双卡结果、冷输入召回和复测步骤见[基准记录](benchmarks/2026-12-04-v0224-summary.md)。

## v0.2.23 b542–b543 RDNA3 深度优化：IQ3_S 单路反超 0.1.43、IQ4_XS 提速 10%–21%（2026-12-03）

- **引擎改动**：
  - 多卡分层支持 `STRATA_HC_REQ8=1`（`WeightTable::load_hc_q8` 按层过滤、`prefill.cpp` `bf16_proj` 按卡 `scratch[64]`、`generate.cpp` 解除多卡限制与按卡加载），释放 ~0.51 GiB 显存回补专家缓存并解锁单发射 `STRATA_GR_FUSED=1`。
  - 补齐流水线窗口下的 `STRATA_LAB_RDNA_ROUTE_PUBLISH=1`（`route_publish_all` / `native_router_top10_publish`）。
  - 合入上游 PR #7353 HIP wave32 IQ2/IQ3 内核；新增 `Q5_0` 中心化 8-lane DPP `Split<6>`（覆盖 UD-IQ4_XS 33/48 下投影层，实测 665–712 GB/s）、`IQ4_XS` `Split<23>::apply_u` + `EdGrid<23>` 及 `expdec` DPP 归约补齐；双 7900 XTX 上 `iq_multi_parity` 与 `expdec_bench` 均 0 失败。
  - 修复 `PleTable::gather_batch` 在 `--ple-io ram` 下多余的 `madvise` 与重复锁、双路 `slot_mtp` 漏共享 `--mtp-q4 all` `dense4_`、`Verifier::sample_rows` O(S²) 惩罚构建与分页拷贝、单路 `pl_adapt()` 关键路径阻塞；新增默认关闭的 `STRATA_MTP_GREEDY_PENALTY=1`。
- **三组交错正式门（两档统一运行开关：`HC_REQ8 + GR_FUSED + ROUTE_PUBLISH + RDNA_MMVQ + COMBINE_CPU + FUSE_WAIT + POOL_DEP + EXPDEC=0 + GU_SWIGLU + RDNA_KQ_ALL + SPEC_COST`，关闭 `IO_PREFETCH/PF_GATE/LOOKAHEAD`）**：
  - **IQ3_S（同窗对决现役 0.1.43）**：r1 11/12 胜；r2 两条单路 3/3 正式反超（中文单 132.5→136.5 +3.0%、首字 0.37→0.22s；代码单 169.1→170.9 +1.1%、每窗 14.32→13.78 ms）；双路单步快 3.4%–7.8%（代码双引擎 274.3 vs 273.8 rows/s，HTTP 合计差异归因于 0.1.43 批处理槽未施加 `presence_penalty=1.5`）。v9 100 题质量门 85/100（100 题中位速度 140.1→146.9 tok/s），冷 10K 预填充 1749.9 tok/s。
  - **UD-IQ4_XS（同窗对决旧 dev/0.2.23，24/24 全胜）**：r2 中位数 103.2→115.1（+11.5%）、154.4→170.3（+10.3%）、115.0→139.2（+21.0%）、189.2→221.1（+16.9%，引擎 207.5→251.9 rows/s）；v5 30 题 28/30，冷 10K 预填充 1319.0 tok/s。
- 详见[基准记录](benchmarks/2026-12-03-v0223-b543.md)，公开模板 `rdna3/dual-xxs.template.json` 已同步更新。`main` 未动。

## v0.2.23 迁移完成（2026-11-28）

- 导入上游 v0.2.23（Qwen 引擎 0.1.70）到 `vendor-0223`，与 dev/0.2.22 已验证配置合并为 `dev/0.2.23`（合并 `90551fa`）。fork 保留的全部引擎改动干净合入：双方都改过的三个文件（`CMakeLists.txt`、`expert_source.hpp/.cpp`）自动合并，仅 `AGENTS.md` 按 v0.2.22 迁移的先例取 fork 侧。
- 在 IQ3_S 上（涡轮卡 2300 MHz 频率限制生效，与 b521–b524 不可比）：v0.2.23 优化版与 v0.2.22 优化版持平——热态四路 109.7/160.8/138.2/213.9 对 108.5/166.0/140.2/214.2 tok/s，全部在 ±3% 内；v0.2.23 原版 54.0–56.1/99.3–100.8/65.3–68.2/100.0–100.9，与 v0.2.22 原版持平（上游在 Qwen/HIP 路径只有 `moe_fused_iq.cu` 与 `native_expert.cpp` 两个文件变化，无可测速度影响）。详见[迁移记录](benchmarks/2026-11-28-v0223-integration.md)。
- 本轮未跑质量门（合入的开关路径逐位一致，但采纳前仍需冻结探针与回滚门）。现役与 `main` 未动。

## v0.2.22 首批双路专家缓存（2026-11-26）

- `STRATA_PIPE_ADAPT_EVERY=first` 在首个发生专家换入的并发批次排空后关闭并发期刷新。首批代码双路合计 187.69 → 216.55 tok/s，三对均提升，配对中位 +15.70%。后续代码双路 +0.02%，中文双路 −2.47%。开关保留为实验选项。图预捕获和持续刷新对照、正确性覆盖及复测步骤见[实验记录](benchmarks/2026-11-26-v0222-first-batch.md)。

## v0.2.22 first campaign completed (2026-11-26)

- Imported upstream v0.2.22 (Qwen engine 0.1.69) and retained the validated v0.2.21 RDNA3 profile on `dev/0.2.22`. Three-load stock and migrated measurements are complete: Chinese single/dual 65.60/111.91 to 123.40/182.81 tok/s, code 80.90/112.79 to 162.00/237.20 tok/s. All 26 frozen token probes and forced rollbacks agree. The new RAM reserve switch changes neither raw nor scored allocation on this 96 GB profile, so the default is retained. See the [summary](benchmarks/2026-11-26-v0222-summary.md); production and main are unchanged.

## v0.2.21 first campaign completed (2026-11-26)

- The [summary](benchmarks/2026-11-26-v0221-summary.md) compares stock, the migrated profile and both historical optimized baselines. GR fusion is inactive for this BF16 layer split; CPU dot-x4 loses 0.89% geometrically over three alternating pairs and is not adopted. All windows restored production; no main or deployment change.

## v0.2.21 migration (2026-11-26)

- Imported upstream v0.2.21 (engine 0.1.67) and merged the adopted dev/0.2.20 RDNA3 profile on `dev/0.2.21`. All 26 frozen adopted-profile token probes and forced rollback counts match; no new failures in the six-case capped objective screen. Three-load medians: Chinese single/dual 121.00/184.53 tok/s, code single/dual 168.90/245.50 tok/s, 65% to 130% over stock. The [integration record](benchmarks/2026-11-26-v0221-integration.md) retains per-load variability and limitations. Production and `main` remain on the measured legacy baseline.

## CPU pool workers 9 vs 12 on the adopted profile (b478, 2026-11-24)

- 9 vs 12 workers on the adopted profile: arms identical at all 26 frozen probes, but 9 workers lost on every lane (Chinese single -2.67%, Chinese dual -3.65%, code dual -2.56%); 12 kept. See the [b478 record](benchmarks/2026-11-24-v0220-pool9-adapted-b478.md).

## --spec-min-p 0.35 does not qualify (b481, 2026-11-24)

- Against 0.5 on the adopted profile: Chinese single +1.96% (two of three pairs), Chinese dual +0.57%, code single -2.51%, code dual +0.63%. The lower threshold offered more guesses at a lower acceptance rate (Chinese 0.655 to 0.611). Not adopted; the profile keeps 0.5. See the [b481 record](benchmarks/2026-11-24-v0220-specminp-b481.md).

## CPU frequency governor is neutral (b480, 2026-11-24)

- `performance` against `powersave` on the adopted profile, switched only inside the candidate loads and restored after each one: Chinese single +1.76% and code single +1.46%, Chinese dual -0.75% and code dual -1.39%, with token-identical arms. Not adopted; the frequency ramp is not where the remaining single-lane time goes. The host was verified back at `powersave`. See the [b480 record](benchmarks/2026-11-24-v0220-governor-b480.md).

## v0.2.20 campaign summary (2026-11-24)

- One page for the whole line: adopted changes with their paired gains, the three-way numbers, the findings worth keeping and what remains. See the [summary](benchmarks/2026-11-24-v0220-summary.md).

## CPU pool workers 16 vs 12 on the adopted profile (b479, 2026-11-24)

- 16 vs 12 workers on the adopted profile: arms identical at all 26 frozen probes; Chinese single -3.27% (1/3); Chinese dual -2.26% (2/3); Code single -1.33% (1/3); Code dual -0.89% (1/3) — not adopted, 12 kept. See the [b479 record](benchmarks/2026-11-24-v0220-pool16-adapted-b479.md).

## RDNA hyper-connection read adopted under quality review (b477, 2026-11-24)

- `STRATA_GR_RDNA=1` with `STRATA_GR_FUSED` absent is now part of the development template, together with the gfx1100 exact subset and `STRATA_EXPDEC=1`. Three pairs, each faster in all three: Chinese single +5.61%, Chinese dual +5.03%, code single +3.84%, code dual +4.69%; TTFT 4.5% to 6.6% lower. Code dual (239.46) is above the historical production figure (235.83); the other lanes remain 4.4% to 15.7% below.
- The change alters the summation order, so it was gated by a declared review instead of token identity: the control still matches the frozen reference, the candidate differs only on the 7 raw Chinese greedy probes, sampled and code probes and the objective suite agree, and the scored texts show no degeneration. Production restoration was verified; no deployment or `main` change. See the [b477 record](benchmarks/2026-11-24-v0220-grdna-adoption.md).



- The upstream RDNA GR port aborted at the first graph capture only because `STRATA_GR_FUSED` was present in the environment (it allocates the fusion barrier during capture even when set to 0). With the variable absent and `STRATA_GR_RDNA=1` the kernels run on gfx1100.
- Diagnostic, not adopted: Chinese single +7.35%, code single +5.98% and code dual +5.50% in three pairs, Chinese dual +2.48% in the two complete pairs (one 806-token natural stop). The kernel changes the summation order: 7 of 14 raw Chinese greedy probes differ from the frozen reference (first difference at token 7 or 21), while all sampled and code probes, and the objective suite, are unchanged. See the [b476 record](benchmarks/2026-11-24-v0220-grdna-diagnostic.md).

## CPU pool workers: 9 instead of 12 (b475, 2026-11-23)

- With `--pool-workers 9` every worker is pinned to its own physical core and the engine's oversubscription warning disappears. All 26 reference probes and the 35/21 forced rollbacks held. Three pairs: Chinese dual +2.69% (faster in all three), Chinese single +2.41%, code single +0.76%, code dual -1.73% (within the 2% guardrail). Meets the adoption rule with a trade-off: about 2.5% on the Chinese lanes for a little code-dual throughput.
- Recorded as an opt-in choice; the automatic-cache template is unchanged. Production restoration was verified. See the [b475 benchmark](benchmarks/2026-11-23-v0220-pool9.md).

## Parallel batch-slot stack is neutral on this profile (b474, 2026-11-23)

- Seven parallel-stack switches (checkpoint pool, slot checkpoint move and batch-synced copy, batch GDN groups, batch attention rows, QSA slots) kept the 26 reference probes but moved every lane by less than 1.3%. Under KV streaming the engine keeps one attention launch per row, so the row merge is inactive here. `STRATA_BATCH_SELF_COMMIT` was excluded because it disables pipelined MTP. Not adopted; the gfx1100 default tables are now exhausted for this profile. See the [b474 record](benchmarks/2026-11-23-v0220-parallel.md).

## STRATA_GDN_SPLIT rejected on the exact + EXPDEC profile (b473, 2026-11-23)

- The switch kept all 26 reference probes and the 35/21 forced rollbacks, but lost median throughput on Chinese dual (-6.70%), code single (-2.32%) and code dual (-2.43%); Chinese single was flat (+0.34%). Not adopted; the profile stays at the b472 configuration. Production restoration was verified. See the [b473 record](benchmarks/2026-11-23-v0220-gdnsplit.md).

## STRATA_EXPDEC adopted on the exact profile (b472, 2026-11-23)

- Adding `STRATA_EXPDEC=1` to the four exact overrides kept all 26 reference probes and the 35/21 forced rollbacks, with no new objective failures. Three pairs: Chinese single +2.92% and Chinese dual +3.55%, each faster in all three pairs; code lanes within 1%. TTFT changes stayed within 0.7%.
- Recorded as an opt-in development profile only. Production restoration was verified; no deployment or `main` change. See the [b472 benchmark](benchmarks/2026-11-23-v0220-expdec.md).

## gfx1100 hipBLASLt long-prefill screen (b466, 2026-11-23)

- At matched expert residency, the 100401 hipBLASLt table improved diagnostic prefill rates by 4.1% at 8,192 fresh tokens and 5.5% at 16,384. Actual table dispatch was observed, but all long token streams differed across arms despite the short reference and objective checks passing. The output-preservation gate blocked formal scoring and adoption.
- No profile change. Production restoration was verified. See the [b466 benchmark](benchmarks/2026-11-23-v0220-hipblaslt.md).

## v0.2.20 integration and gfx1100 exact subset (b459–b464, 2026-11-23)

- Integrated upstream engine 0.1.66. Automatic expert-cache sizing missed the frozen 0.1.65 reference; matching actual residency restored all 26 token and finish comparisons and the 35/21 forced rollback counts. The standalone development baseline did not score because one Chinese dual request stopped at 713 tokens.
- The four-switch exact subset passed the matched-residency quality gates and the three-pair adoption rule. Chinese dual improved from 161.36 to 171.58 tok/s (+6.34%, faster in all three pairs); Chinese single fell 1.42%, within the 2% guardrail. All TTFT changes were within the 5% guardrail. The measured profile is opt-in; the automatic-cache template is unchanged.
- Recorded the pristine v0.2.20 baseline and the three-way throughput/TTFT comparison in the [b464 benchmark](benchmarks/2026-11-23-v0220-exact.md). Production restoration was verified; no deployment or `main` change.

## v0.2.19 stock baseline and three-way throughput comparison (b458, 2026-11-23)

- The pristine upstream 0.1.65 build completed two fresh loads using upstream tuning defaults, without compatibility overrides. Medians were 63.4 / 112.6 / 79.7 / 106.5 tok/s for Chinese single/dual and code single/dual. The optimized b457 build gained 44–99% against stock but remained 13–19% below the historical production 0.1.43 baseline. Production restoration was verified; no runtime configuration changed.
- Keep the three series in future optimization summaries. Reuse the production and same-version stock baselines while their identities and the measurement protocol remain unchanged. See the [b458 benchmark](benchmarks/2026-11-23-stock-vs-optimized.md).

## Reference v2 pinned on engine 0.1.65; dev/0.2.19 integration complete (2026-11-23)

- b457 self-reproducibility window: TWO full validation passes (raw 14 + sample 12 each, four fresh loads) reproduced token-for-token on all 26 probes with identical forced rolls (zh 35 / code 21) — pass-1 pinned as reference v2 (rdna3/reference-0.1.65.json, 0.1.65/0f4ae265 provenance, supersedes the b442 reference whose divergence b456 attributed upstream). The dev/0.2.19 integration is complete: merged tree behaviorally == pristine upstream, self-reproducible, objective clean, restores verified.
- Bonus two-load throughput baseline on 0.1.65 (pinned template): zh single 120.7 / dual 162.0, code single 158.3 / dual 200.4 tok/s medians — zh single at parity with 0.1.64, dual lanes 5-9% below (to be confirmed against the paired machinery in the screen rounds). All gates green before the reference pin; production restored+verified (58854970).
- Next: the gfx11 default-table screens (exact -> WMMA -> parallel) run against reference v2; the rdna port capture fix follows. See the [b457 record](benchmarks/2026-11-23-refv2.md).

## Attribution closed: the 0.1.65 divergence is upstream's, the merge carry is output-neutral (2026-11-23)

- Pristine upstream build (vendor c84f22a, zero carry, binary ce560089) vs the dev/0.2.19 merge (0f4ae265), same pins/config/seed: **zh-serial/zh-repeat/zh-pw2 byte-identical across arms** (96 tokens each), both diverging from the pinned reference at token 12 (98144 vs 97427). Predeclared verdict: upstream_source — a legitimate engine 0.1.65 numeric step; the fixed-zero graph/pool-queue carry is proven output-neutral.
- Upstream also dropped the penalty-aware pipeline (penalized requests decode serially on 0.2.19-pristine) — and the merged line's pipelined path yields identical tokens: scheduling-only, re-confirming the b421/b447 class across engine versions.
- Next: b457 self-repro window pins reference v2 (0.1.65 provenance), then the gfx11 default-table screens and the rdna port fix. Production restored+verified after all nine windows. See the [attribution record](benchmarks/2026-11-23-v0219-attribution.md).

## dev/0.2.19 integrated: merged, built, running; the reference gate holds at zh token 12 (2026-11-23)

- Upstream v0.2.19 (engine 0.1.65, 55 commits/278 files) triggered the campaign's documented reopen condition. Merged on dev/0.2.19 (vendor c84f22a + carry/fix chain to 72744d1): upstream ports supersede rdna_gr_local/rdna_kquant_lab/zero_pcie_plan (dropped); the adopted fixed-zero graph, pool queue, PLE-snap test and probes carry. Five build iterations converged (binary 0f4ae265); production restored+verified after all four validation windows.
- Two upstream-port hazards pinned for later screens: STRATA_GR_FUSED=1 (old inert template pin) makes the persistent fusion query occupancy inside the first capture (illegal, abort); the port's BF16 branch then SEGFAULTS inside the captured window graph on discrete gfx1100 -> STRATA_GR_RDNA=0 for the integration. Upstream's +7.5% decode (Strix Halo) rides this port - fixing+screening it on our card is a candidate.
- With the port off, the engine runs end-to-end: all 14 raw probes complete and the frozen reference gate fails closed exactly as designed - every Chinese probe diverges at token 12 (rolls 30->35), every code probe bitwise. Attribution pass next (suspects: the new staged HC read, verify.cpp +178, the plan-loop rework). The three NEW gfx1100 default tables (24 exact + 12 WMMA + 9 parallel switches) stay pinned off via STRATA_GFX11_DEFAULTS=0 and are the next screen batch. See the [integration record](benchmarks/2026-11-23-v0219-integration.md).

## Per-bucket profile A/B closes the campaign: the gap is pool row delivery, mapped kernel by kernel (b453, 2026-11-22)

- Paired diagnostic on the identical test config: production binary (0.1.43) vs dev binary (0.1.64) under the same strict VERIFY_PROFILE (same fused-path set disabled → comparable buckets), plus a dev LIGHT arm (fused on). Paired strict walls: dev +2.94 ms/window (zh), +3.44 (code); the net bucketed delta (+3.43/request) reconciles.
- The map: compute kernels at parity or dev-better (round 33 confirmed on today's line, no hidden kernel regression); the dominant net-positive delta is the CPU-expert row delivery — waitCPU +1.48 ms/window on stage 1, +0.97 on stage 0 (qsa +0.45..0.64) — offset by dev's 5× cheaper copy+combine (legacy front-loads rows inline; dev defers to the pool). This is the wait chain of round 33, now measured larger; the five bounded repairs of it all measured negative on throughput, and the look-ahead keeps its eroded premise. Fused paths worth ~−0.5 ms/window on 0.1.64.
- Per the predeclared rule (no new ≥0.5 ms non-chain regression bucket) **the optimization campaign closes**: ~2× stock single-lane decode, TTFT below production, quality equivalent, every lever measured-closed with a complete evidence chain. Attempts 1–4 aborted fail-closed on harness gates (0.1.43 prints no io-prefetch line and no verifier node listings; a missing --batch 2; an over-strict window-count check) — production 0.1.43 restored and verified after every attempt. A new round opens on an upstream version, model, or hardware change. See the [record](benchmarks/2026-11-22-profile-ab.md).

## MTP drafters on the front card: quality holds, the solo lanes collapse (b452, 2026-11-22)

- First round under the user-authorized quality deliberation (bar: no-worse, not bitwise; divergence is recorded evidence). Both arms ran the exact b450 binary (88c08615…, zero overlay), only STRATA_MTP_STAGE0 differed. Every deliberation gate passed: objective failure sets identical in both arms (case 19 wrong in both — the b448 flip was the truncated profile, not placement), 12-prompt real-set deliberation clean (3/12 byte-identical, ratios 0.74–1.14, no degeneration), placement proven per load (off CUDA1 / on CUDA0), off arm bitwise on the pinned reference, on arm diverging on 5/14 probes (zh rolls 30→34, recorded).
- The speed screen **rejected**: zh single **−14.81%**, code single **−4.49%** median — both beyond the −2% line — while both dual lanes improved (+5.10% / +3.11%). Frozen windows confirm the sign: front-card windows +0.95…+2.83 ms with the chain sharing the card (the configuration mtp.cpp's own comment warns about), and stage 1 waits on stage 0's hand-off, so the solo pipeline pays for the front card's contention while the bottleneck card's +517 slots only pay the batch lanes. The b447 +3–6% solo ceiling is refuted; the placement axis is now measured in all three configurations and closed. STRATA_MTP_STAGE0 stays 0; template unchanged; production 0.1.43 restored and verified. See the [record](benchmarks/2026-11-22-stage0-auto.md).

## MTP draft stream at the lowest priority: solo lane pays, screen fails (b451, 2026-11-22)

- First code-level screen on the 0.2.18 line: a 7-line mtp.cpp overlay (reverted after the screen) turned `STRATA_MTP_HIP_PRIO` into a level — negative maps to the range's lowest end (gfx1100: `1..-1`) with a `lowered` announcement. Binary `b78af7f2…` from a clean overlay-verified build (base/patched hashes pinned in provenance). All quality gates passed: both arms bitwise-reproduce the pinned reference (rolls 30/22), objective unchanged, graph signatures identical between arms — the cross-arm graph-equality gate is restored for priority-class screens because a stream priority moves neither weight nor capacity.
- The predeclared screen **failed**: no workload faster in all three pairs (zh single −1.44% median, zh dual +2.00%, code single +0.06%, code dual +10.52% — each dual lane lost one pair). The frozen-load window diagnostic explains why: lowering the priority makes solo windows ~0.1 ms/window SLOWER (zh pw2 +0.13, forced +0.12) — the deferred chain delays the next stage-0 launch that waits on it, the two-orders-smaller mirror of b421's raised arm (+1.08 ms). The contention is asymmetric; the default interleaving is already near-free. **All three priority levels are now measured — the axis is closed, the template keeps the switch unset.**
- Two windows aborted fail-closed along the way, both recorded: a gate-design fix (this template loads THREE drafters — solo + two `--batch-mtp` slots — so a healthy on-arm announces three identical lines, not one), and a first-of-its-kind spontaneous early stop (zh solo stopped naturally at 395 tokens under live adaptation; no reroll by design). Production 0.1.43 verified restored after every window. See the [screen record](benchmarks/2026-11-22-mtp-prio-low.md).

## dev/0.2.18 validated: bitwise-identical to dev/0.2.17, first screen at parity (2026-11-22)

- The vendor merge (engine 0.1.64) completed with ZERO conflicts and the validation confirmed the prediction: all 26 frozen probes bitwise-identical to the pinned 0.1.63 reference (the 0.1.63→0.1.64 bump is behavior-transparent for this workload — upstream 0.2.18 adds the Hy4-Flash model family without touching the Qwen3.8 decode path). Two-load screen at parity: Chinese single/dual 121.5/170.1, code single/dual 166.7/220.8 tok/s medians; no regression. Production 0.1.43 verified restored. See the [integration record](benchmarks/2026-11-22-v0218-integration.md). Template metadata: 0.2.18-rdna3.1 / 0.1.64.

## dev/0.2.17 validated: the reference divergence chased to upstream #6110, first screen at parity (2026-11-22)

- Six measured bisect windows isolated the frozen-probe divergence vs the 0.2.16 baseline to ONE upstream line: the #6110 stage-trim fix (`trim = ... && !stage_trim`) — 0.2.16 trims stage weights twice on a two-card split, 0.2.17 once, and with `--trim-stage-weights` set that changes the residency the run starts with. With that single line restored to 0.2.16 the ENTIRE integration (upstream v0.2.17 + b437–b441) reproduces the adopted baseline bitwise (14 raw + 12 sampled probes, forced rolls 32/23). Excluded with measured runs along the way: the rope HIP rounding hunk, all 10 changed GPU kernel files, b437's own restructure, verify.cpp/mtp.cpp.
- The completion run (b443) on the integrated binary passed every gate: self-reproducibility (a fresh load reproduced the first run token-for-token on all 26 probes), internal consistency, objective (same five shared failures), graph structure. Two fresh-load scored screens: Chinese single/dual 125.9/163.7, code single/dual 162.1/200.2 tok/s medians — parity with the adopted 0.2.16 arm within this rig's pair spread. Production 0.1.43 verified restored after every window.
- Next candidates on the new line: `STRATA_POOL_DEP` (upstream-measured −2.9% window, bit-exact), `STRATA_SPLIT_CPU_SHARE`, `STRATA_SLOT_READ_WIDE/_AHEAD`, the P2P pair. See the [integration record](benchmarks/2026-11-22-v0217-integration.md).

## dev/0.2.17: upstream v0.2.17 integrated, engine 0.1.63, measured baseline pinned (2026-11-22)

- Imported upstream v0.2.17 (engine 0.1.63; 339 changed / 389 added / 14 removed files vs v0.2.16) on top of the five experiment commits b437–b441. Manual conflicts were five files: `expert_source.cpp` (kept the b437 planner wrap; upstream's peer-P2P scatter tail and the #6023 peer-resident note ride along), `verify.cpp`/`verify.hpp`/`generate.cpp` (CRLF-vs-LF whole-file conflicts; re-merged on normalized content — zero genuine conflicts in verify.hpp/generate.cpp, two in verify.cpp resolved keeping the RDNA3 `log_hip_graph_nodes` refactor + upstream's STRATA_L2_PF block and the #5636 pending-error drain), and `expert_source.hpp` (both field sets kept).
- Upstream 0.2.17 defaults that shift the measured baseline are pinned OFF in the template pending their own screens: `STRATA_POOL_DEP=0` (dependency-batched pool schedule) and `STRATA_SPLIT_CPU_SHARE=0` (CPU prefill share armed by default on a two-card split). `STRATA_ADAPT_FETCH=2` was verified CC12-only (gfx1100 unaffected); `STRATA_ROUTE_TAIL_SKIP=0` stays as the now-upstream default; L2 prefetch is CUDA-only at runtime.
- Template deployment metadata: `0.2.17-rdna3.1`, engine 0.1.63, revision `v0217-shstream-aux-pool12-zero-pcie`; `source-snapshot.json` records the v0.2.17 API-tarball provenance (codeload unreachable) and the 28 local engine changes. Build and paired validation on 66 to follow in the integration record.

## Shared-expert gate/up pair: probe-pinned but coverage too small to screen (2026-11-21)

- Extended `native_mmvq_pair` to IQ4_XS gate/up pairs behind default-off `STRATA_LAB_RDNA_SH_PAIR`. The probe pinned the real boundaries: bitwise vs both solo kernels for even `n_out` at cols 1..8 (including captured replays and the discriminating 642 shape), a ~1e-7 relative difference at odd `n_out` (guard falls back), and a pre-existing lab-family pair inconsistency at 642 (recorded, not gated). Frozen token/rollback/sampled/objective gates all passed with the pair active. Measured coverage is only 4 front + 2 final layers (−12 nodes per window pair, ~0.7%), far below the node-analysis estimate, and the scored screen aborted on one early-EOS burst — the switch stays off; see the [record](benchmarks/2026-11-21-sh-pair.md).
## Shared-expert fork stream confirmed on the fixed-zero template (2026-11-21)

- First paired screen of `STRATA_SH_STREAM` on the current template (carried =1 since r28, never A/B'd there; production runs the HIP default off). The fork arm won every workload median (+3.78% / +0.09% / +2.07% / +3.39% for zh/code single/dual) with TTFT medians down 2.4–3.4%, so the predeclared removal rule did not fire and the template keeps `=1`. The fork's extra per-layer quantize (qdedup is fork-exclusive) does not outweigh its cross-stream overlap on this dual-card doorbell path; the single-GPU HIP evidence in the engine comment does not transfer. See the [paired record](benchmarks/2026-11-21-sh-stream-ab.md).
## Pinned penalty-history upload rejected (2026-11-21)

- Staged the solo pw2 penalty upload through page-locked memory and removed the full-stream synchronize that protected the pageable buffer. All frozen-output gates passed byte-identically (token IDs, sampled repeats, continuation, graph histograms). The service pairs rejected it: Chinese single/dual fell in every pair (−5.81% / −4.68% medians); the sync was useful pacing, not a bottleneck. Host-blocking at this upload is ruled out of the remaining window gap. Switch stays off; see the [paired record](benchmarks/2026-11-21-pin-penalty-hist.md).
## PLE history snapshot fusion stays off (2026-11-21)

- Combining history advance and snapshot removed one node per snapshotted row on the front stage. Both HIP probes and frozen token, rollback, and sampled continuation checks passed. Three fresh-load pairs changed median decode or batch throughput by +4.03% / −0.18% / −2.24% / +1.70% for Chinese single/dual and code single/dual. No lane improved in all three pairs; the development template is unchanged. See the [paired record](benchmarks/2026-11-21-ple-history-snap.md).
## Fixed-zero PCIe host planner (2026-11-21)

- Added a default-off indexed routing planner for eligible grouped host plans. Frozen token IDs matched and both stages published plans faster, but the three service pairs did not show a general gain (Chinese single −1.70%). Keep the template unchanged. See the [paired record](benchmarks/2026-11-21-zero-pcie-plan.md).
(PLE history advance and snapshot fusion: one node fewer per row, no service gain (off))
(Pinned penalty-history staging: removing the post-upload stream sync costs the Chinese lanes (off))
(Shared-expert fork stream confirmed on the fixed-zero template (keep STRATA_SH_STREAM=1))
(Shared-expert gate/up pair launch: probe-pinned, coverage too small to screen (off))

## Fused-A8 port rejected on the real binary (2026-11-21)

- Redid the fused-vs-split HC ablation on the real production binary (`58854970…`, its own runtime config; the earlier attempt had unknowingly tested an upstream 0.1.62 package with no legacy HC kernels): split costs ~0.3 ms/window on Chinese (service −4.0% single / −1.8% dual) and nothing on code. **The fused-A8 single-launch port is rejected** — a grid-barrier port into overlapping development graphs is not worth one lane's ~2%. See the [record](benchmarks/2026-11-21-real-fused-ablation.md).

## CORRECTION: no production incident; official arms were measuring an upstream package (2026-11-21)

- The same-day campaign's "production at half speed" conclusion was wrong: the campaign preflight's engine path has pointed at the 2026-11-19 update package (an upstream 0.1.62 build, `bdec5453`) since 11-18, and that binary has always measured ≈57–75 single-lane under this methodology (matching the R26 stock row). A four-lane probe of the live service (real 0.1.43, `58854970…`) measured 139.5 / ~204† / 188.3 / ~269† — its historical speed. The same-day pairs stand as dev-vs-stock (+21% to +117%); dev trails real production by ~11–14% on single lanes. Preflight engine paths are no longer trusted for production-representative arms. See the [corrected record](benchmarks/2026-11-21-legacy-dev-sameday.md).

## File-tier prefetch off (2026-11-21)

- `STRATA_IO_PREFETCH=0` also disabled routing look-ahead on the tested mapped `experts.bin` configuration. Across three fresh-load pairs, Chinese single/dual and code single/dual throughput changed by −2.21% / +0.14% / −2.12% / +3.03%. Frozen texts matched across arms and modes. The template is unchanged; see the [paired record](benchmarks/2026-11-21-file-tier-prefetch-off.md).

## Residency-upload deadlock fixed; local Q8 rejected (2026-11-21)

- Root-caused the flaky layer-24 stall: the adaptive tier's thread called the residency upload's blocking legacy-stream `cudaMemcpy` beside pipelined windows — a host↔GPU circular wait with the window spin kernels (reproduced 3/3 with a scoring-then-load recipe; captured by gdb before the watchdog). `res_put` now uploads async on a per-device stream and only waits in serial-window mode; six recipe cycles clean, frozen four-mode parity byte-identical.
- The freed-up three-pair Q8 confirmation: −4.5%/−3.8%/−2.4%/+0.2% — **local Q8 rejected**; BF16 stays the default. See the [resolved record](benchmarks/2026-11-21-hc-q8-resolved.md).

## Local HC Q8 confirmation blocked (2026-11-21)

- The three-pair confirmation of local Q8 HC weights on the adopted baseline could not run: 2 of 8 Q8 loads deadlocked at the layer-24 CPU-expert dispatch and were killed by the watchdog with an identical signature; three targeted reproductions (fresh load, two-load sequence, exact warmup body) ran clean, so the race is flaky. The one completed pair shows no clear gain. Local Q8 stays off until the deadlock is root-caused. See the [blocked record](benchmarks/2026-11-21-hc-q8-blocked.md).

## Pool compute queue / async C (2026-11-21)

- Implemented the pool-serve redesign as `STRATA_LAB_RDNA_POOL_QUEUE=1` (default off): a lock-free 4-slot SPSC ring feeds one runner thread that is the pool's only caller and raises C per ring. Frozen texts byte-identical; throughput −9.0%/−4.8%/−10.4%/−5.7% (medians) — **not adopted**. The inline synchronous design is confirmed the best serve model tested on this rig; the remaining gap is structural window scheduling. Also documented an unexplained `std::system_error(EPERM)` from `pthread_mutex_unlock` in a HIP-build worker thread (the reason the ring is lock-free). See the [record](benchmarks/2026-11-21-pool-queue.md).

## Legacy fused-A8 ablation attempt (2026-11-20)

- Ran the production 0.1.43 binary with `STRATA_GR_FUSED` 1 vs 0 under the frozen protocol: inconclusive, because 0.1.43 does not reproduce texts across identical requests on this rig while the development engine does (a role reversal of the R14–R20 instability). The HC fused-A8 port is deprioritized against the pool serve model's larger 2.4 ms/window wait chain. See the [attempt record](benchmarks/2026-11-20-legacy-fused-ablation.md).

## Light profile of the adopted baseline (2026-11-20)

- Single frozen load with `STRATA_VERIFY_PROFILE=1` + `STRATA_VERIFY_PROFILE_LIGHT=1` on the adopted template binary: bucket-level determinism to 0.01 ms; waitB/PCIe ≈ 0.05 ms confirms the fixed-zero graph; the surviving host wait chain is ~2.4 ms/window (stage-0 waitA ~1.0 + stage-1 waitCPU ~1.7); HC reads ~2.9 ms/window combined. Ranks the pool serve model as the next target, then the HC fused A8 port. See the [diagnostic record](benchmarks/2026-11-20-light-profile.md).

## MTP draft stream priority screen (2026-11-20)

- Verified gfx1100's stream priority range (1..-1) with a live probe, then screened `STRATA_MTP_HIP_PRIO=1` on the dual-card template: Chinese dual +3.83% in every pair, Chinese single −2.63% median, code lanes flat; frozen texts byte-identical. Not adopted. Added a diagnostic log line to `mtp.cpp` that reports the applied priority and range. See the [screen record](benchmarks/2026-11-20-mtp-prio.md).

## Routing look-ahead off screen (2026-11-20)

- Tested `STRATA_LOOKAHEAD=0` on the dual-gfx1100 template: Chinese dual improved in all three pairs (+8.03% median) but code single regressed in all three (−2.17% median); frozen serial/pipelined/forced-rollback texts stayed byte-identical across arms. Not adopted; the look-ahead stays on. A first campaign attempt aborted on its own config assertion before scoring and production was restored automatically. See the [screen record](benchmarks/2026-11-20-lookahead-off.md).

## Fixed-zero expert PCIe verifier graph (2026-11-20)

- Added a default-off HIP/gfx1100 experiment that omits the expert PCIe branch from verifier graphs only on a fixed-zero two-card split. Cross-card activation hand-off and ordered DMA publication remain unchanged.
- Confirmed 156/132 fewer nodes on the two stages, exact token IDs in the frozen checks (including forced rollback and batch), and a working nonzero-share fallback. The ordered-flag test passed on both cards.
- Three fresh-load pairs at 1,024 output tokens improved median Chinese single/dual and code single/dual throughput by 3.7%/7.1%/4.6%/1.2%. Enabled in the fixed-zero dual-card development template (`shstream-aux-pool12-zero-pcie`), not in the engine defaults. Production 0.1.43 was restored without changing its configuration. See the [validation and measurements](benchmarks/2026-11-20-zero-pcie-graph.md).

## dev/0.2.16 异步C设计与驻留/页缓存假设关闭（2026-11-20）

- 架构分析(无新测速):ExpertPool是串行批机器——serve线程自身参与相计算、批状态复用,双批次并发需要双池;异步C因此退化为"每stage独立serve线程+独立池"的结构项目。驻留率两版持平(21785对21636槽),dev的miss读全部页缓存命中(0存储读)——驻留与页锁补充假设均不成立。
- 结论:dev流水线使单窗口CPU专家需求相对现役串行翻倍,等待是这需求的调度伪影;重排(r37)与量化(r41)已被数据否决,剩余唯一路径为多线程serving(每stage独立serve线程+池),规格见`benchmarks/2026-11-20-round42.json`。
- 本轮无源码改动;现役未动。

## dev/0.2.16 池trace工具与服务量化（2026-11-20）

- 新增:serve路径的`STRATA_VERIFY_TRACE`请求尾转储(此前仅超时转储)——池逐ring握手面包屑成为常规诊断工具。trace证实:四verifier竞争(pw2每级两个),服务节奏约0.5ms/ring,存在单verifier贪心连做20-24个ring(约5ms)的突发,期间另一级干等——即stage-1 waitCPU的饿死机理。
- 新增默认关闭的`STRATA_LAB_RDNA_SERVE_QUANTUM=N`(每次service()至多服务N个ring):q4单路+5.0%但双路-3.4%/代码单-2.0%,q8全负,**不采纳**——平滑突发以双路批处理换单路时延,不划算。
- 至此三个有界调度修复(重排r37/直抬B r37/量化r41)全部以数据否决;等待链(+0.82ms)的闭合需要跨窗口工作预跑的serve模型重设计,为专门工程。记录见`benchmarks/2026-11-20-round40-41.json`;测后现役恢复。

## dev/0.2.16 串行分解与分割平衡收官（2026-11-20）

- 第38轮(无新测速,取自r35日志):dev串行窗口31-33ms的首次完整分解——池等待13.5ms、**图执行本身约14.6ms(无计数器覆盖,串行暴露/流水线隐藏)**、commit/emit 0.79+draft 1.3+adapt 0.3-1.5(现役全为0且其等待全部内嵌于GPU-reach wait)。流水线模式的verify内仍有约3.1ms未归因项。结论:等待链修复必须让池在ring之前预计算(跨窗口前瞻),重排类修复已被第37轮证明不足。
- 第39轮:layer-split平衡筛选——24/24双路变差(145.2/199.3),28/20引擎SIGABRT崩溃,**26/22保持最优**,该方向关闭。
- 记录见`benchmarks/2026-11-20-round38.json`、`round39.{md,json}`;测后现役恢复。

## dev/0.2.16 重叠调度有界修复未过确认（2026-11-20）

- 机制定位:waitB来自`raise_flag_b_ordered`的粘滞`copy_used_`(空计划也要等拷贝流排空),stage-1 waitCPU来自泵序D→A→B(新窗口)→s1(老窗口)的饿死;现役双卡实为串行解码(min_st=3)。`--pipeline-windows 0`在dev单路崩至60/75,不可用配置复现。
- 新增两个默认关闭开关(构建`f5d5838`):`STRATA_LAB_RDNA_B_DIRECT`(以已执行计数判定可直抬,#5096危害仍覆盖)与`STRATA_LAB_RDNA_PUMP_AGE`(老窗口stage-1优先)。R36初筛pumpage四路+2.8~8.8%,R37 1024×3确认全部回落(-2.5/+0.6/-0.8/-0.3%),**均不采纳**;单次768筛选±4%臂位漂移再次得到验证。
- 闭合等待链(+0.82ms)需跨窗口池预跑(look-ahead),属流水线结构改动,列为后续专项。记录见`benchmarks/2026-11-20-round35-37.md`;三轮测后现役恢复。

## dev/0.2.16 HC量化重筛收官（2026-11-20）

- 第34轮在已采纳组合上重筛HC Q8/Q8+A8(现役生产即Q8+A8,dev移植版为BF16):hcq8混合(-2.2/+2.5/-1.8/0),hcq8a8全负,均不采纳;核对源码确认`STRATA_GR_FUSED`屏障仅作用于本身已更慢的A8读,接通亦无法翻盘。HC差距(+0.38ms/窗口)归入内核launch/占用级专项。
- 至此34轮内配置/参数/单路径候选全部筛完并留证;剩余为两项代码级专项:generate.cpp窗口重叠调度(+0.82ms等待链)与HC内核launch差异(+0.38ms)。记录见`benchmarks/2026-11-20-round34.md`;测后现役恢复。

## dev/0.2.16 服务态轻量剖析与最终归因（2026-11-19）

- 新增`STRATA_VERIFY_PROFILE_LIGHT=1`(构建`75a1968c`):保留阶段时间戳但八处融合门控改为`prof_blocks_fusion()`,生产执行不变;补上插桩会关融合导致服务态无法归因的缺口,保留为后续标准工具。
- 服务态阶段表对现役插桩表(中文主阶段):等待链+0.82ms、HC读取+0.38ms为仅有的两块差距;计算核−0.16ms、copy+combine−0.19ms开发版反超(convab融合与SH_STREAM的服务态效果首次可见:ab 0.20→0.04、shared+quant 0.65→0.04)。
- 至此差距归因闭环:后续专项为generate.cpp窗口重叠调度(打+0.82ms的CPU专家等待)与HC内核launch/占用差异(+0.38ms)。记录见`benchmarks/2026-11-19-round33.md`;测后现役恢复。

## dev/0.2.16 窗口效率旋钮终筛（2026-11-19）

- 第32轮筛`--pipeline-windows 3`、`--spec-min-p 0.45`、`--mtp-max-t 4`、`--spec 5`:全部为负或混合,现有参数(pw2/spec4/min-p0.5/max-t3)确认为该构建最优。结合第29轮回滚率与每窗口token数两版持平的观察,**开关与参数层的空间至此清零**;剩余差距(约−15%/−12%/−18%/−10%)全部在每窗口重叠调度成本,后续唯一方向为generate.cpp窗口重叠设计本体的专项移植/重设计。
- 记录见`benchmarks/2026-11-19-round32.md`;测后现役恢复。

## dev/0.2.16 服务态等待归因与路由发布融合移植（2026-11-19）

- 第29轮仅开`STRATA_DECODE_TIMING`(融合路径不变)对照:开发版窗口16.18ms vs 现役13.41ms,**GPU-reach wait 11.80 vs 10.09(+1.71ms)为最大差距块**,host plan +0.17ms次之,开发版CPU切片反而略低——等待链差距在重叠设计而非CPU计算本身。
- 移植现役路由发布融合:新增默认关闭的`STRATA_LAB_RDNA_ROUTE_PUBLISH=1`(构建`4bd26459`),多token top-10与resident doorbell一次发射;仅普通路径接管,resident-plan/doorbell-store/always-publish/route-prior等保持原路径,shared-expert晚分叉流序不变。
- 1024×3对照基本持平(中文双+1.1%其余噪声内),一次内容级提前结束(844/1024)记录,**不采纳**;冻结跨臂串行文本逐位一致,融合与分离路径bit级等价,正确性留档。找回单个旧路径仍不等于找回现役重叠设计;后续剩余方向为窗口重叠调度整体与HC内核残余。
- 记录见`benchmarks/2026-11-19-round29-31.md`;测后现役恢复。

## dev/0.2.16 草稿层HC融合确认收口（2026-11-19）

- 第28轮以第27轮最终构建(`5614920c`)1024×3确认第25轮筛选候选:`STRATA_QFUSE_HC=1`各路噪声内(对照114.08/155.18/148.84/212.62,-1.6%/+0.2%/+0.2%/-0.2%);Q32+QFUSE_HC为-1.3%/-0.5%/+1.9%/+2.0%,代码两路受益但中文单路退化,均不采纳,维持默认关闭。开关级候选至此全部筛完。
- 增加英文`rdna3/README.md`总览(与中文日总结互补);工作树来源表述统一为`cennac-rdna3-dev`分支。无源码改动,所有流达到1024预算,测后现役恢复。见`benchmarks/2026-11-19-round28.md`。

## dev/0.2.16 CPU结果合并迁移与全天总结（2026-11-19）

- 确认开发版继承的 `STRATA_COMBINE_CPU=1` 没有实现；新增独立默认关闭的 `STRATA_LAB_RDNA_COMBINE_CPU=1`，直接合并CPU映射结果与GPU命中结果，省去复制／命中加和，保留原等待与shared gate。限制适用路径并保留回退，非HIP后端不引用新API。
- 两卡各600组逐位／图重放／哨兵检查和240次非法参数拒绝零失败；最终探针补全零CPU／GPU／shared边界并重测通过。冻结专家自适应和后缀草稿后，对照／实验两组中文与代码的串行重复、流水线、强制回滚文本均一致。有限三题冒烟均2/3，不宣称完整质量通过。
- 第26轮1024×3：对照中文单／双117.70／163.49、代码单／双159.60／212.89；CPU合并115.40／162.78、159.20／214.11 tok/s，约−2.0%／−0.4%／−0.3%／+0.6%，没有全面收益，保持默认关闭。最终平台隔离改动没有改变HIP引擎二进制哈希，第27轮另做确认与冻结验证。
- 汇总已采纳的惩罚流水线、BF16 HC、shared stream、aux CPU放置与pool12，以及未采纳实验、质量边界和剩余等待链差距，见 `benchmarks/2026-11-19-summary.md`。开发版仍未追平现役，不合入main；两轮测后恢复现役，配置／运行中二进制核对通过，所监测AER增量及GPU故障为0。

## dev/0.2.16 BF16 HC 32列核与调度边界验证（2026-11-19）

- 新增默认关闭的 `STRATA_LAB_RDNA_GR_Q32=1`：BF16 HC up每组32列，可在没有全局计数器时融合q8_1图像；保留逐行求和顺序，没有跨工作组自旋。Q8/A8路径不变。
- 保留调用方的融合策略，禁止把未写入图像误报为已生成。探针经实际调度入口检查T=1…8、apply/inject、零值、图重放及关闭融合后的回退；两卡共1600字段、192图像／哨兵、132图重放、256调度返回值及64未写入检查零失败。
- 第24轮1024×3：对照中文单／双115.80／162.84、代码单／双156.50／216.59；Q32为116.60／159.85、157.80／213.72 tok/s，双路略慢，不设为默认。两组冻结串行重复／流水线／强制回滚本轮均一致，三题冒烟仍2/3；此前重复输出不稳定的诱因仍未定位。
- 第23轮显式绑核及tasks13均无全面收益，未采纳；末尾对照显示约3%会话漂移，保留否定结果。全部详细速度、首字、资源、失败与恢复记录见 `benchmarks/2026-11-19-round23.md`、`round24.md`。
- 第25轮单独打开草稿层 `STRATA_QFUSE_HC=1`，确认Q32的无计数器图像入口实际生效；768输出初筛119.40／159.72、157.60／214.25 tok/s，代码双路持平，没有全面收益，保持默认关闭。三轮均恢复现役，原配置／运行中二进制哈希一致，所监测AER计数无新增。

## dev/0.2.16 CPU池扩容采纳与TSUM崩溃记录（2026-11-19）

- `--pool-workers` 8→12 于1024×3确认:中文单115.63(+5.0%)、双162.13(+3.4%)、代码持平;pool16不如12,swiglu代码-7.9%否决,lfuse混合未采纳。模板更新为 `shstream-aux-pool12`。
- **`STRATA_TSUM=1` 在 gfx1100 引擎加载期 SIGABRT 崩溃**(exit -6),含TSUM的组合未测;保留为否定证据,勿在gfx1100启用。
- 本日三次采纳(SH_STREAM、AUX、pool12)累计交错对照:zh单+6.9%、zh双+5.5%、code单+4.4%、code双+1.1%;对现役剩余差距约−17%/−13%/−22%/−10%。
- 记录见 `benchmarks/2026-11-19-round21-22.md` 及JSON/实验计划;无源码改动,测后现役恢复。

## dev/0.2.16 SH_STREAM＋AUX_CPUS 采纳与一致性检查失效发现（2026-11-19）

- 按第十三轮归因筛选调度/放置类开关并确认：`STRATA_SH_STREAM=1`＋`STRATA_AUX_CPUS=auto` 于1024×3对照中文单112.36（+3.9%）、双164.27（+6.9%）、代码单152.57（+4.5%）、双212.18（+0.7%）。两开关不改浮点算术，模板已更新（`shstream-aux-stage1`），对现役差距收窄至约−16.5%/−7.4%/−16.4%/−7.5%。
- copyprio（本轮−0.5/−0.9%代码路）与 coldov4 未采纳；shstream 单独亦未采纳（zh双仅+1.1%）。
- r16-shstream 一次内容级提前结束（977/1024，`stop`）按设计记录并中止该战役；连同第九轮事件共两次，均为SH臂，继续监控。r17 确认十二流全部有效。
- **方法论发现：当日下午起冻结串行重复检查在本机对纯对照配置也失败**（热/冷加载共4组对照、6/6中文），与开关无关；此前各轮以该检查作否决依据的结论作废（exact1 的否决仍以其更慢独立成立），诱因未定位，列为开放问题，恢复可复现前该检查不用于开关甄别。
- 无源码改动；记录见 `benchmarks/2026-11-19-round15-17.md`、`round18-20.md` 及同名JSON/实验计划；测后现役恢复。

## dev/0.2.16 冻结归因与CPU分发对照（2026-11-19）

- 核对本地工作树两候选：`STRATA_IQ3S_EXACT1`已被上游收编为`STRATA_CPU_IQ_ALL_EXACT1`（五格式ggml逐位路径，默认关），其速度收益经`STRATA_IQ_MT_MIN=1`已在当前组合兑现；`STRATA_PIPED_ADAPT_EVERY`的上游等价物在layer-split上被排除，不移植。对照审计见`validation/2026-11-19-switch-audit.md`。
- 第十三轮冻结插桩逐阶段对照（512输出单路）：现役重建10.27/10.87、开发版12.20/12.81 ms/窗口；开发版慢约1.9ms，约45%为等待链（waitB+PCIe grp+waitCPU 0.21→1.04），18%为HC读取残余，copy+combine开发版更好。剩余差距指向未移植的重叠调度与HC内核，不是CPU分发内核。
- 第十四轮768输出对照：MT_MIN=1对照组中文单/双108.8/155.3、代码143.4/201.8 tok/s；ALL_EXACT1臂−3.4%/−3.9%/−4.1%/持平且中文冻结串行重复文本不一致（nt=1与成组舍入不同，违反窗口不变性），不采纳；无MT_MIN的ggml臂更慢，确认MT_MIN=1最优。
- `iq_avx2_parity`在本机CPU全量零失败（含exact行）；exact1开关生效日志、引擎阶段表、逐次数据保留在`validation/round14-*`与`benchmarks/2026-11-19-round13/14.json`。无源码改动，模板与main不变，测后恢复现役。

## dev/0.2.16 分格式迁移与MTP窗口核对（2026-11-19）

- 增加默认关闭的K-quant实验类型选择，支持只启用模型内部的IQ4_XS／Q6_K投影；空值、非法列表或未知类型完全回退，不更换IQ3_XXS权重。
- 十个独立进程共4000组数值检查及100组图重放通过；未选格式与上游逐位一致，补上实际选中格式日志。微基准计时改为显式开启。
- 1024输出、每项三次：中文单／双路115.4／155.9→111.7／160.3，代码154.8／211.5→156.3／216.8 tok/s。中文单路退化，没有成为新的全面更优组合，默认模板与main均不变。
- 将普通解码窗口计数与每组六条单路请求逐条对上：中文窗口耗时17.23→17.14ms，但窗口数515→532，更多窗口抵消局部计算收益；不能将短测+3.5%宣称为稳定提升。
- 冻结条件下中文／代码串行重复、流水线及强制回滚文本一致；三题冒烟仍均2/3，订单算术失败。测试后核验现役二进制、原配置和端口恢复，未新增AER或GPU故障。


## dev/0.2.16 阶段定位与K-quant迁移（2026-11-19）

- 对现役和开发版做GPU阶段计时；区分诊断模式与正常服务，不将插桩成绩当作生产速度。
- 完成共享专家流、复制优先级、专家SwiGLU融合筛选，保留一次提前EOS；没有改变默认模板。
- 核对实际权重，补上IQ4_XS、Q6_K、IQ3_S及适用Q4_K/Q5_K的main稠密投影核，新增默认关闭的`STRATA_LAB_RDNA_KQUANTS=1`，仅gfx1100进入。
- 两卡各400组数值、边界、列一致性、成对发射与图重放通过，最大相对L2误差`1.69e-7`；冻结条件下中文、代码的串行重复／流水线／强制回滚文本一致。
- 同构建三次对照：中文单／双路113.9／155.1→111.3／162.9，代码152.0／210.3→156.2／220.6 tok/s。双路约+5%，中文单路有退化，保留独立开关，未合入main。
- 三题格式／算术冒烟两组均2/3，不能宣称完整质量通过。详细速度、首字、MTP接受率、资源与失败记录见第八至十轮。

## dev/0.2.16 后续实验（2026-11-19，未改变默认组合）

- 接通复用上游Q8_0权重的HC Q8/A8读取，修正探针对未定义`lo`工作区的比较，保留初次失败证据。没有额外分配旧R8权重；没有启用跨工作组自旋屏障。
- 迁移保持上游求和顺序的small-format wave32布局，并为实际Q5_K输出头增加独立实验开关；两卡各400组逐位检查及图重放通过。
- 记录融合、行分组、Q8/A8、精确MMVQ与输出头布局的筛选及三次复测。Q6开关因实际输出头为Q5_K而未生效，明确保留为无效开关重复对照。
- Q5_K头局部4列耗时下降27.5%，整机仅约±1%，没有确认全面收益，不替换默认模板。该轮中文111.9／156.3、代码152.9／212.6 tok/s（单路decode／双路整批）。
- 冻结条件下中文与代码的串行重复、流水线和强制回滚文本一致；有限格式冒烟仍有算术失败，不宣称完整质量通过。全部实验完成后恢复现役，未合入main。
- 复现开关、数值探针、源码哈希和各轮速度／首字／资源记录见`experiments/`、`validation/`与`benchmarks/2026-11-19-round*.md`。

## v0.1.43-rdna3.1（legacy-20261110）

- 以实际运行的 engine 0.1.43 优化版作为主分支基线。
- 汇总 RDNA3 计算核、单请求流水线、双请求调度、MTP、专家驻留刷新、会话复制等现役改动。
- 收拢实际构建采用的源码覆盖层和依赖，避免依赖机器上散落的旧静态库。
- 保留上游及参考实现的许可证和来源说明。

## v0.2.16-rdna3.1（开发中，engine 0.1.62）

- 在正式版源码上增加可选的惩罚历史流水线支持。
- 筛选草稿设备、草稿长度、硬件队列数量、HC v3 和 HC 量化。
- 实验迁移 BF16 RDNA3 HC read；尚未达到主分支性能，不合入 main。
- 详细结果、提前 EOS 和一致性检查限制见各轮测试记录。

本开发分支已纳入惩罚历史流水线及BF16 HC read源码、数值探针和验证输出。最佳组合中文单路113.2、双路合计156.9，代码单路150.9、双路合计208.3 tok/s；未达到main，不合并。
