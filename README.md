<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="app/host/public/brand/strata-lockup-dark.svg">
    <img src="app/host/public/brand/strata-lockup-light.svg" alt="Strata" width="340">
  </picture>
</p>

<h3 align="center">Run powerful AI on your own computer.</h3>
<p align="center">Chat, code and work with images, locally.</p>

<p align="center">
  <a href="#models">Models</a> · <a href="#install"><b>Install</b></a> ·
  <a href="#hardware">Hardware</a> · <a href="#tools">Tools</a> ·
  <a href="#help">Help</a> · <a href="#support-strata">Support</a>
</p>

<p align="center">
  <a href="https://github.com/Niko1221/Strata/releases/latest"><img src="https://img.shields.io/github/v/release/Niko1221/Strata?label=download&color=0ab887" alt="Download Strata"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/Niko1221/Strata" alt="MIT license"></a>
  <a href="https://github.com/sponsors/Niko1221"><img src="https://img.shields.io/badge/Sponsor-EA4AAA?logo=githubsponsors&logoColor=fff" alt="Sponsor Strata on GitHub Sponsors"></a>
  <a href="https://buymeacoffee.com/strataengine"><img src="https://img.shields.io/badge/Buy_me_a_coffee-FFDD00?logo=buymeacoffee&logoColor=000" alt="Support Strata on Buy Me a Coffee"></a>
</p>

<p align="center"><sub><b>English</b> · <a href="docs/lang/README.zh-CN.md">简体中文</a> · <a href="docs/lang/README.ja.md">日本語</a> · <a href="docs/lang/README.de.md">Deutsch</a> · <a href="docs/lang/README.fr.md">Français</a> · <a href="docs/lang/README.es.md">Español</a> · <a href="docs/lang/README.pt-BR.md">Português</a> · <a href="docs/lang/README.pl.md">Polski</a></sub></p>

**Free, open source, and yours to run.** Use Strata on your desktop or with your favorite coding tools. No account needed.

## RDNA3 fork

本仓库在上游 Strata 之上维护面向 AMD RDNA3（gfx1100）的优化版。`main` 现在是 Strata v0.2.44（引擎 0.1.96）加本仓库的 RDNA3 优化：Qwen4-35B-A3B 的三个单卡模板在这一版上量过，是本机现在服务的配置；Flash-Next 的模板仍钉在 v0.2.28-rdna3.1，IQ3_S 是那时双 RX 7900 XTX 上的日用配置。

### 速度：上游 v0.2.29 原版与优化版

Qwen3.8-Flash-Next IQ3_S，每个请求输出 1,024 token，同一组频率和功耗限制下，三个构建排在同一窗口里，按上一版、原版、优化版、优化版、原版、上一版的顺序各独立加载两次，每次加载跑两轮，取四轮中位数，单位 tok/s。单请求取引擎报告的解码速度；双并发取两路输出 token 总数除以整批墙钟时间。双卡各行里，上一版（v0.2.28 b553，测这张表时本机在用的二进制）按本机服务配置运行，原版与优化版按公开模板原样运行，只换二进制；单物理卡一行的三个构建都按公开单卡模板原样运行，在另一个窗口里测。

| 场景 | 上一版 v0.2.28 b553 | 上游 v0.2.29 原版 | v0.2.29 RDNA3 优化版 |
|---|---:|---:|---:|
| 单物理卡（v0.2.28 的测量，这一版未重测） | 73.90 / 72.45 / 78.35 / 84.75 | 63.35 / 61.90 / 67.85 / 70.15 | **73.20 / 74.75 / 79.10 / 88.00** |
| 双卡单请求（中文） | 124.60 | 57.10 | **124.35** |
| 双卡双并发（中文） | 178.25 | 110.15 | **175.20** |
| 双卡单请求（代码） | 158.45 | 69.80 | **158.90** |
| 双卡双并发（代码） | 229.80 | 108.45 | **235.50** |

单物理卡一行是 v0.2.28 的测量（那一版的三列是 v0.2.24 b547f、v0.2.28 原版、v0.2.28 优化版），这一版没有重测：上游从 v0.2.28 到 v0.2.29 没有改单卡路径上的 RDNA3 内核。它是四个数字，按中文单请求、中文双并发、代码单请求、代码双并发的顺序，与下面各行的顺序一致：三个构建都按公开单卡模板 [single-xxs.template.json](rdna3/single-xxs.template.json) 原样运行在一张白金卡上，同一窗口里上一版、原版、优化版、优化版、原版、上一版各独立加载一次、每次两轮。优化版相对原版逐轮配对 +15.7% / +22.2% / +15.9% / +22.6%（都是 4/4），相对上一版 −0.6% / +2.9% / +1.3% / +2.6%，是同一水平。单卡模板与双卡模板的差别在卡上放得下多少专家：8 token 窗口、预留 256 MiB、20,480 个驻留 K/V 位置、卡上不放视觉编码器（`configure.py --gpu N` 选卡）。一张 24 GB 的卡只放得下约 9,600 个专家（共 24,576 个），其余留在内存里由 CPU 计算，单卡因此明显慢于双卡；两个并发请求在单卡上依次服务，双并发的数字与单请求相近。原因与筛选过程见基准记录。

优化版比上游原版快 59%–128%。优化版与上一版二进制、v0.2.25 到 v0.2.28 的 RDNA3 版属于同一速度水平：三个二进制都按本机服务配置运行的两个窗口里，优化版对上一版逐轮配对在 −9% 到 +3% 之间，八轮中位 123.60 / 176.55 / 159.30 / 230.00 对 126.05 / 176.20 / 160.00 / 232.35。这一版的优化版是全部 RDNA3 改动在上游 v0.2.29 源码上的迁移。逐轮数据、首字时间见 [v0.2.29 基准记录](rdna3/benchmarks/2026-12-09-v0229-iq3s.md)。

优化版相对上游原版的主要改动：

- gfx1100 上的 wave32 DPP 归约和零 LDS MMVQ 解码核，覆盖更多形状，并修正了若干核的编译器调度退化。
- 超连接读取用单发射核和对齐的 int8 权重，多卡分层下也能启用。
- 路由的 top-k 与门铃发布合并为一次启动；CPU 算完的专家行直接在 GPU 上合并，等待并入后续内核。
- CPU 专家池的 AVX2 多 token 内核（IQ3_S、Q5_0、Q2_0 等），配合自适应换入，约四分之三的路由专家常驻显存。
- 合入上游的 wave32 IQ2/IQ3 内核补丁。

原版与优化版两列的运行参数就是公开模板 [dual-xxs.template.json](rdna3/dual-xxs.template.json) 的内容，没有针对这台机器做任何绑定：专家池 12 个线程；辅助线程由引擎自动放置（`STRATA_AUX_CPUS=auto`），先放在主机线程所在核的另一个超线程上，其次是没有专家池线程的物理核，从不与专家池线程同核。本机服务自己用的配置是专家池 8 个线程、辅助线程固定在 CPU 9 和 19；在 v0.2.27 上同一窗口里与模板原样对比，中文两项持平，代码单路和代码双并发慢 4.7% 和 6.6%。引擎会提示 12 个线程超过了这台机器的物理核数；实测让它自己选 9 个，单请求慢 1%–3%，双并发快 2% 左右。复测 IQ3_S 时把模板里的权重路径换成 IQ3_S 的四个文件，模型名写成 `Qwen3.8-Flash-Next-IQ3_S`。

### Qwen4-35B-A3B：单张 RX 7900 XTX

上游为 Qwen4-35B-A3B（35B 参数，每 token 激活 3B）另做了单卡引擎 `strata-q4-lite`。官方 Balanced 档，10,240 个专家全部在显存，草稿层开启；同一张白金卡、同一窗口里各独立加载两次、每次两轮，取四轮中位数，单位 tok/s：

| 场景 | 官方 0.1.74 发行版 | v0.2.27 RDNA3 优化版 | 优化版相对官方 |
|---|---:|---:|---:|
| 单请求（中文） | 73.10 | **108.05** | +47.4% |
| 单请求（代码） | 72.85 | **124.20** | +70.1% |
| 两个并发请求（中文） | 72.75 | **102.55** | +42.0% |
| 两个并发请求（代码） | 73.20 | **124.15** | +71.0% |

这个引擎一次只处理一个请求，两个并发请求依次服务，合计速度与单请求相近。优化版在这个引擎上只有一处改动：RDNA3 上默认打开图。上游的 HIP 构建默认关图，依据是 RDNA4 上开图更慢；而推测解码的验证窗口只能通过图启动，所以官方 AMD 版的草稿层加载了却从不使用。拆开看，不带草稿层时开图本身快 6% 左右，其余来自草稿层。优化版的输出与官方发行版逐字相同。用 v0.2.27 源码自建、不作改动的原版与官方发行版处在同一水平，快 1.6%–1.8%。不自己编译的话，给官方发行版设 `STRATA_Q4_GRAPH=1` 也能让草稿层工作，但这次实测是 94.65 / 108.25 tok/s，比源码构建慢约 10%。[基准记录](rdna3/benchmarks/2026-12-05-qwen4-35b-a3b.md)

同一个主引擎按 `q4_lite` 形状构建之后（`-DSTRATA_GEOMETRY=q4_lite -DSTRATA_HIP_Q4_OPT=ON`，引擎 0.1.77），GGUF 权重也能在一张卡上放下全部专家并使用 DFlash2 草稿器。同一张白金卡（测试时机器上只接了这一张 XTX），公开提示，贪心、不带惩罚项（`bench.py --presence-penalty 0`），每请求输出 1,024 token，单请求，各配置独立加载两到三次取中位，单位 tok/s：

| 配置（同一个二进制、同一份 UD-Q4_K_M 权重） | 中文 | 代码 | 7,891 个输入 token 之后 | 32,587 个输入 token 之后 |
|---|---:|---:|---:|---:|
| MTP K2，专家缓存由引擎自定 | 93.1 | 98.2 | 未测 | 未测 |
| DFlash2，专家缓存由引擎自定 | 122.8 | 154.8 | 未测 | 未测 |
| DFlash2 + Flash-Next 开关集 + 专家全驻留 | 205.0 | 275.7 | 242.9 | 236.8 |
| 公开模板 2026-12-11 版：再加 `STRATA_HC_Q8=0`、`STRATA_GDN_CHUNKED=1` 和 160k 草稿词表 | 208.65 | 321.05 | 313.35 | 305.0 |
| 公开模板原样（2026-12-14 版，v0.2.30，引擎 0.1.79 的优化版）：再加预填充开关集与解码开关集 `STRATA_XTX_FUSE=402560` | **213.10** | **330.40** | **336.90** | **298.35** |
| 公开模板原样（2026-12-16 版，v0.2.31，引擎 0.1.80 的优化版）：再加六位解码融合 `STRATA_XTX_FUSE=435706` | **227.80** | **303.30** | **328.05** | **303.70** |
| 公开模板原样（2026-12-19 版，`GPU_MAX_HW_QUEUES=3`；v0.2.35，引擎 0.1.85 的优化版，两轮并列；v0.2.34 的优化版同速） | **226.0 / 227.1** | **302.3 / 301.1** | **325.0 / 311.2** | **279.2 / 293.3** |

最后一行是 [single-qwen4-dflash2.template.json](rdna3/single-qwen4-dflash2.template.json) 的内容，没有针对这台机器做任何绑定；对第一行 +124% / +227%，32K 输入的预填充是 3,737 tok/s。各行不在同一个窗口里测，这张表与上面那张也不可比（引擎构建、权重、草稿器都不同）。百题测评：第三行 79/100，最后一行 75/100，同一份权重上的 MTP K2 参照 78/100；100 题分辨不出 ±3 分，最后一行的两个开关会改数值路径。现役服务没有换到这个配置。[基准记录](rdna3/benchmarks/2026-12-11-qwen4-single-dflash2.md)

倒数第二行是上一版模板，在 v0.2.30 的优化版二进制上测；同一窗口里只换二进制，原版 v0.2.30 是 128.25 / 177.65 / 165.30 / 160.70，优化版对它 +66% / +86% / +104% / +86%。原版要把 `--vram-reserve-mib` 从 256 改成 1900 才肯启动，预留变大对它的影响没有单独测。升级到 v0.2.30 本身不改变速度，也不改变输出；多出来的这一截来自模板新加的两套开关，其中预填充那套会改输出：百题测评 80/100，上一版模板是 75/100，100 题分辨不出 ±3 分。预填充开关集让提示读入快了不少：8K 输入 3,808 → 4,326 tok/s，32K 输入 4,312 → 5,695 tok/s。之后模板又加了一个 `STRATA_PF_HC_REGION=1`（提示路径少借五分之一的专家槽），长提示的读入再快 5% 到 7%，首 token 更早，四路 tok/s 与输出都不变。另外四条不同风格的提示（中文科普散文、中文小说、带注释的算法代码、英文设计文档）在同一个窗口里也测了，优化版是 155.70 / 145.70 / 288.95 / 179.55 tok/s，原版是 93.85 / 83.05 / 146.25 / 102.25。现役服务没有换到这个配置。[基准记录](rdna3/benchmarks/2026-12-13-qwen4-single-v0230.md)

表格最后一行是现在的模板（2026-12-16 版，修订号 `qwen4-single-dflash2-20261216a`），在 v0.2.31 的优化版二进制上测：比上一版多开了 `STRATA_XTX_FUSE` 的六位（8、16、32、64、2、256），把 GDN 与全注意力层的几对小投影并成一次启动。它们改变舍入，贪心解码在接近平局的地方会选到另一个 token，之后就是另一段文本，所以自由续写的四路读数有升有降（+7.0% / −9.9% / +4.1% / −2.4%），不能当作这项改动的效果。用引擎的强制重放在相同的文本上比，八段文本都是正的，平均快 3.4%，草稿接受数持平；百题测评 79/100，上一版 80/100。另四条不同风格的提示是 167.10 / 149.35 / 273.70 / 182.85 tok/s。提示读入：8K 输入在一次加载的第一轮是 3,813 tok/s，之后约 5,100；32K 输入约 6,000。现役服务没有换到这个配置。[基准记录](rdna3/benchmarks/2026-12-15-qwen4-single-v0231.md)

表格最后一行之后，v0.2.33、v0.2.34、v0.2.35 三次升级都没有改变速度和输出：v0.2.35 的优化版与 v0.2.34 六路差距在 1% 以内、八份文本逐字相同，百题测评 79/100、100 条回答逐字相同。最后一行是两轮并列，测在白金卡上；12-19 装回第二张卡后每张卡到 CPU 只有 PCIe 3.0 ×8，解码不变，提示读入比 ×16 时慢（8K 输入约 5,100 tok/s，32K 约 6,000）。同一窗口里上游 v0.2.35 原版按同一份模板、`--vram-reserve-mib 1900` 运行是 161.7 / 233.1 / 245.5 / 204.6。上游这一版对这张卡的改动是把 `STRATA_SPEC_COST=1` 改成默认开，模板早就显式设着，所以两列都没有变化。优化版在中文上领先约 40%，主要差在驻留：24 GB 的卡上原版只放得下 9,080 个专家（稠密 Q8_0 矩阵的打包副本多占 1,275 MiB，上游的就地打包只在 CUDA 上生效），把优化版压到同样的驻留数后两版中文持平；优化版的内核优势在提示读入（+34% 到 +40%）和代码、长提示的解码（+11% 到 +22%）。两张卡上更好的用法是把单卡配置跑成两个数据并行副本：两个请求各自保持单路速度（227 / 206、291 / 322），按批次墙钟合计 405 / 576 tok/s，v0.2.35 与 v0.2.34 相同。[v0.2.35 基准记录](rdna3/benchmarks/2026-12-20-qwen4-single-v0235.md)、[两张卡的记录](rdna3/benchmarks/2026-12-19-two-cards-queues.md)

双卡 GGUF 路径使用官方 HIP 主引擎 0.1.74，22/18 分层、两组流水线 MTP K2。实测中文单路 / 双路合计为 97.60 / 145.55 tok/s，Python 为 106.90 / 166.35 tok/s。测试用权重为 UD-Q4_K_XL。[双卡基准与配置](rdna3/benchmarks/2026-12-06-qwen4-dual-mtp.md)

### 测试机器

- 显卡：AMD Radeon RX 7900 XTX 24 GB ×2（Navi 31，gfx1100），Sapphire，两张型号不同：一张白金版（PULSE），一张涡轮版。主板 Z490，每张卡接 CPU 的 8 条通道，链路为 PCIe 3.0 ×8。现役策略里涡轮卡限制在 2300 MHz / 231 W，白金卡 2500 MHz / 272 W；同一频率下两张卡同速，功耗上限不是瓶颈，见[功耗上限与频率上限的实测](rdna3/benchmarks/2026-12-20-xtx-power-clock-policy.md)。
- CPU：Intel Core i9-10900T ES（工程样品；系统报 "Genuine Intel CPU 0000"，不报型号），10 核 20 线程，支持 AVX2，不支持 AVX-512。模板用 12 个线程组成 CPU 专家池（在这台机器上其中 9 个各占一个物理核，另外 3 个不绑定），1 个线程跑主机循环。
- 内存：96 GB DDR4-2933。
- 系统：Ubuntu 26.04.1 LTS；ROCm 10.1.0（HIP 7.16）。
- 运行方式：本机现在服务的是 Qwen4-35B-A3B（UD-Q4_K_M）在一张白金卡上，DFlash2 草稿、10,240 个专家全部驻留、128K 识图配置；Flash-Next 的双卡配置是第 0–25 层在一张卡上、第 26–47 层在另一张卡上，MTP 推测解码，4 token 窗口、最多 3 个草稿 token。

### 校验范围

v0.2.29 优化版在两张卡上各通过稠密投影、MMVQ、GDN、MMVF、路由窗口、IQ 多 token 和 IQ3_S AVX2 专家核 7 组逐位校验，其中稠密投影各 4,080 项无失配；上游的超连接读取自检在两张卡上都通过，CPU 惩罚窗口测试通过。IQ3_S 的百题测评（本机服务配置）86/100，上一版 b553 是 84/100：没有上一版过而这一版不过的题，多过第 3、54 题，其余逐题一致。IQ4_XS 档这一版没有测。

本机的 IQ3_S 服务从 2026-12-06 起运行上一版 v0.2.28 b553：服务配置只换了可执行文件和部署元数据。换完后同一窗口里新旧二进制按同一服务配置对比，新一版逐轮配对 +1.2% / −1.7% / +1.9% / +3.3%（中文单路、中文双并发、代码单路、代码双并发），是同一速度水平。v0.2.29 优化版是同一水平、百题多 2 分，尚未切到服务上。

Qwen4-35B-A3B 的单卡 Balanced 优化版只改了图的默认值，在四路公开提示、两轮上的贪心输出与官方发行版逐字相同；这个档位没有跑百题测评，也没有测采样路径。GGUF 单卡路径（UD-Q4_K_M，DFlash2 草稿器）跑了百题测评：不带那两个开关的配置 79/100，2026-12-11 版公开模板的配置 75/100，同一份权重上的 MTP K2 参照 78/100；现在的模板加上了会改数值的预填充开关集，v0.2.30 优化版二进制上是 80/100；100 题分辨不出 ±3 分。它的 Flash-Next 开关是原样搬到 Qwen4 形状的，没有在这个形状上重做逐位校验；采样路径同样没有测。

v0.2.35 优化版在一张 RX 7900 XTX 上通过全部 16 项设备校验：稠密投影 4,080 次比对、MMVQ 528 例、MMVF 行 480 例、路由窗口、IQ 多 token、原生专家、惩罚窗口、驻留计划、gfx11 默认表、融合预填充 MoE，以及 8K 与 32K 上下文的提示注意力（开与不开 `STRATA_PA_PAIR`）。公开单卡模板在这个构建上百题测评 79/100，100 条回答与 v0.2.34 逐字相同。

### 构建、运行与复测

RDNA3 的改动说明、公开运行模板和历史实验见 [RDNA3 notes](rdna3/README.md)，每个版本的实测与合入依据见 [CHANGELOG](rdna3/CHANGELOG.md)。复测入口：[build.py](rdna3/build.py) 构建，[configure.py](rdna3/configure.py) 把模板里的路径占位符填成本机路径，[bench.py](rdna3/bench.py) 是公开提示的请求脚本。Qwen4-35B-A3B 用同一棵源码树构建单卡引擎（`cmake -S engine/src/q4lite -DQ4LITE_HIP=ON -DQ4LITE_HIP_ARCH=gfx1100`），运行方式见它的基准记录。单卡 Qwen4 的 DFlash2 配置另有一份[模板](rdna3/single-qwen4-dflash2.template.json)，`configure.py` 还不处理它，占位符要手工填写。

早期的 0.1.43 基线保留在 [v0.1.43-rdna3.1](https://github.com/cennac/Strata-rdna3/tree/v0.1.43-rdna3.1)。下面的安装章节介绍的是上游 Strata 的发行版。

## Models

<details>
<summary><img src="docs/media/models/deepseek.svg" width="22" alt="" align="middle"> &nbsp;<b>DeepSeek-V4.1-Flash-1214</b></summary>

| Provider | Choices |
| --- | --- |
| **ISTA-DASLab · GSQ-RCO** | IQ1\_S (1.50 bpw, 96.71 GiB), IQ1\_M (1.75 bpw, 112.73 GiB), IQ2\_XXS (2.00 bpw, 129.27 GiB) |

Built-in companions: **DSpark-3 MoE drafter** (7.92 GiB, adaptive on by default), **Engram table** (IQ4\_NL GGUF 103.0 GiB, Q8\_0 GGUF, or official 1214 MXFP8 safetensors 189.1 GiB), and **Vision** (`mmproj-Q8_0` 0.48 GiB / `mmproj-BF16` 0.91 GiB).

Runs directly from GGUF on **12 GiB+ graphics cards** across NVIDIA, AMD, Intel Arc, and Apple Silicon with automatic RAM overflow and a hot-expert VRAM pool.

[DeepSeek-V4.1-Flash-1214 model card](https://huggingface.co/deepseek-ai/DeepSeek-V4.1-Flash-1214) · [ISTA-DASLab GSQ-RCO GGUF](https://huggingface.co/ISTA-DASLab/DeepSeek-V4.1-Flash-1214-GSQ-RCO-GGUF)

</details>

<details>
<summary><img src="docs/media/models/meta.svg" width="22" alt="" align="middle"> &nbsp;<b>Meta Muse-Glimmer 1.5 30B</b></summary>

| Provider | Choices |
| --- | --- |
| **ISTA-DASLab · recommended** | GSQ-RCO IQ2\_XS (10.23 GiB), IQ2\_S (10.99 GiB), IQ3\_XXS (11.76 GiB), IQ3\_S (12.52 GiB) |
| **Unsloth** | NVFP4 (15.24 GiB), UD-Q4\_K\_XL (14.61 GiB), UD-IQ4\_XS, UD-Q5\_K\_XL, UD-Q6\_K\_XL, Q8\_0, BF16 |
| **Meta** | INT4-Q4\_K (14.61 GiB) |

Built-in sidecars: **DFlash-2 drafter** (1.53 GiB) and **Vision** (1.91 GiB).

Fits 11–32 GiB graphics cards across NVIDIA, AMD, Intel Arc, and Apple Silicon, and starts on smaller cards with RAM overflow.

[ISTA-DASLab GSQ-RCO GGUF](https://huggingface.co/ISTA-DASLab/Muse-Glimmer-1.5-30B-GSQ-RCO-GGUF) · [Unsloth GGUF](https://huggingface.co/unsloth/Muse-Glimmer-1.5-30B-GGUF) · [Meta GGUF](https://huggingface.co/meta-models/Muse-Glimmer-1.5-30B-GGUF)

</details>

<details>
<summary><img src="docs/media/models/mistral.svg" width="22" alt="" align="middle"> &nbsp;<b>Mistral 5 NemoChonk Nano</b></summary>

| Pack | Size | Made for |
| --- | --- | --- |
| **Strata Ultra** | 47.22 GiB | Full quality (47 GiB VRAM + RAM) |
| **Strata Compact** | 35.53 GiB | Smaller setups (40 GiB VRAM + RAM) |

Optional sidecars: **DMTP-5 drafter** (1.00 GiB) and **Vision** (1.62 GiB).

Starts on an 8 GiB graphics card with RAM or SSD overflow, and runs faster with more memory.

[Strata packs on Hugging Face](https://huggingface.co/strata-engine/NemoChonk-Nano-95B-A7B-Preview-Strata) · [Engine guide](docs/NEMOCHONK.md)

</details>

<details>
<summary><img src="docs/media/models/qwen.svg" width="22" alt="" align="middle"> &nbsp;<b>Qwen4-35B-A3B</b></summary>

| Pack | Size | Made for |
| --- | --- | --- |
| **Strata Compact** | 11.49 GB | 12 GiB graphics card |
| **Strata Balanced** | 22.64 GB | 24 GiB graphics card |
| **Strata Ultra** | 28.08 GB | 32 GiB graphics card |

**ISTA-DASLab GSQ-RCO (recommended GGUF):** Q3_K_XXS (16.4 GB), Q3_K (18.4 GB), Q3_K_XL (20.1 GB), Q4_K_S (22.0 GB), plus IQ2_S, Q2_K_XL, IQ3_XXS, IQ3_S.

**Unsloth:** UD-Q4_K_XL, UD-IQ4_XS, UD-IQ3_XXS (plus full Unsloth UD/Q8 catalog).

Every pack starts on a 6 GiB graphics card or a Mac with 16 GiB, and runs faster with more memory.

[Strata packs on Hugging Face](https://huggingface.co/strata-engine/Qwen4-35B-A3B-Strata) · [Model guide](docs/QWEN4_35B.md)

</details>

<details>
<summary><img src="docs/media/models/qwen.svg" width="22" alt="" align="middle"> &nbsp;<b>Qwen3.8-Flash-Next</b></summary>

| Provider | Choices |
| --- | --- |
| **ISTA-DASLab · recommended** | Q2\_0, IQ2\_XS, IQ3\_XXS, IQ3\_S. [Coder: IQ1\_M](docs/MODELS.md#coder) for coding. |
| **Unsloth** | UD-IQ4\_XS, UD-Q4\_K\_XL, UD-Q5\_K\_XL, UD-Q6\_K\_XL, Q8\_0 |
| **Gyro · agentionai** | [Gyro-S, Gyro-M](https://huggingface.co/agentionai/Qwen3.8-Flash-Next-Gyro-GGUF). Lower memory use but slower. |
| **Other options** | [Swift 1.5](docs/MODELS.md#swift-15), [NVFP4](docs/NVFP4.md), [OrcaRouter](docs/ORCA.md) |

[Compare sizes, memory needs and compatibility](docs/MODELS.md).

</details>

<details>
<summary><img src="docs/media/models/hunyuan.svg" width="22" alt="" align="middle"> &nbsp;<b>Tencent Hy4-Flash</b></summary>

| Pack | Your RAM | Graphics card |
| --- | --- | --- |
| **SQ-64** | 64 GiB | 8, 12 or 16 GiB |
| **SQ-96** | 96 GiB | 8 or 12 GiB |
| **SQ-128** | 128 GiB | 8 or 12 GiB |

The number in the name is the RAM the pack is made for.

[Hy4-Flash packs on Hugging Face](https://huggingface.co/strata-engine/Hy4-Flash-Strata)

</details>

<details>
<summary><img src="docs/media/models/ling.svg" width="22" alt="" align="middle"> &nbsp;<b>Ling 3.2 Air</b></summary>

| Pack | Size | Made for |
| --- | --- | --- |
| **SQ-96** | 80.88 GiB | 96 GiB+ RAM or 128 GiB unified memory |

Optional sidecars: **MTP drafter** (0.92 GiB) and **Vision** (0.81 GiB).

One pack runs on every supported computer, placing experts on the graphics card, in RAM, or on the SSD as needed.

[Ling-3.2-Air packs on Hugging Face](https://huggingface.co/strata-engine/Ling-3.2-Air-Strata)

</details>

<details>
<summary><img src="docs/media/models/qwen.svg" width="22" alt="" align="middle"> &nbsp;<b>Qwen3.6-35B-A3B · Ornith-1.5-35B-A3B</b></summary>

**Unsloth:** UD-Q4_K_XL, UD-Q6_K_XL, Q8_0. These are the currently documented packs for this model.

**Ornith AI (MIT):** Q4_K_M, Q5_K_M, Q6_K, Q8_0. The same architecture and engine path as Qwen3.6-35B-A3B. Catalog entry from eSPiYa's patch.

[Model guide and compatibility](docs/QWEN36.md) · [Ornith sizes and setup](docs/MODELS.md#ornith-15-35b-a3b)

</details>

<details>
<summary><picture><source media="(prefers-color-scheme: dark)" srcset="docs/media/models/thinking-machines-white.png"><img src="docs/media/models/thinking-machines.png" height="22" alt="Thinking Machines" align="middle"></picture> &nbsp;<b>Inkling 2 Mini</b></summary>

| Provider | Choices |
| --- | --- |
| **Strata** | SQ-20 (19.37 GB), SQ-15 (14.35 GB), SQ-10 (10.47 GB) |
| **GSQ-RCO** | IQ3\_S (11.43 GB) |
| **Unsloth** | UD-Q4\_K\_XL (17.63 GB) |

SQ-20 is made for a 24 GiB graphics card, SQ-15 for 16 GiB and SQ-10 for 12 GiB. A 4 GiB card is enough to start.

[Strata packs on Hugging Face](https://huggingface.co/strata-engine/Inkling-2-Mini-Strata) · [GSQ-RCO GGUF file](https://huggingface.co/ISTA-DASLab/Inkling-2-Mini-GSQ-RCO-GGUF) · [Unsloth GGUF files](https://huggingface.co/unsloth/Inkling-2-Mini-GGUF)

</details>

<a id="the-other-sizes"></a>

Not sure what fits? [Choose a model for your computer](docs/MODELS.md#pick-by-memory).

## Install

<a id="option-a-the-strata-app"></a>

### Desktop app

**[Download Strata for Windows, Linux or Mac →](https://github.com/Niko1221/Strata/releases/latest)**

Install the app, choose a model, and start chatting. There is one installer for each system. On first start the app
downloads the engine for your graphics card. [Help with the installer](docs/INSTALL.md#the-app).

**Windows (WinGet):**

```powershell
winget install Niko1221.Strata
```

<sub>Files: `Strata-0.2.45-windows-x64-setup.exe` · `Strata-0.2.45-linux-x86_64.AppImage` · `Strata-0.2.45-macos-arm64.dmg`</sub>

<p align="center">
  <img src="docs/media/app-chat.png" width="900" alt="Strata desktop app with a chat and live code preview side by side">
  <br><sub>Chat, files and a live preview in one window.</sub>
</p>

<a id="option-b-the-terminal-one-line"></a>

### Terminal app

Prefer the terminal? Install Strata, then run **`strata launch`**.

<details open>
<summary><b>Install commands</b></summary>

**Linux / Mac**

```sh
curl -fsSL --connect-timeout 15 --max-time 120 https://github.com/Niko1221/Strata/releases/latest/download/install.sh -o install.sh && sh install.sh
```

**Windows PowerShell**

```powershell
irm -TimeoutSec 120 https://github.com/Niko1221/Strata/releases/latest/download/install.ps1 | iex
```

On Windows, open a new terminal afterwards. Then:

```sh
strata launch
```

Follow the prompts to download and start a model. [Terminal guide](docs/TERMINAL_LAUNCH.md).

</details>

<p align="center">
  <img src="docs/media/terminal-monitor.png" width="900" alt="Strata terminal app showing model activity, speed, memory and recent requests">
  <br><sub>Watch your model and hardware while it runs.</sub>
</p>

<a id="build-from-source"></a>

[Build from source](docs/SOURCE_INSTALL.md) · [Docker](docs/DOCKER.md) · [Full install guide](docs/INSTALL.md)

<a id="what-you-need"></a>

## Hardware

| Supported hardware | Guide |
| --- | --- |
| **NVIDIA GeForce RTX 20 / 30 / 40 / 50 series** · Windows & Linux | [NVIDIA setup](docs/INSTALL.md#what-you-need) |
| **NVIDIA GTX 10 (Pascal), Tesla P40, Tesla V100** · Windows & Linux | [Older NVIDIA GPUs](docs/OLDER_GPUS.md) · [V100](docs/NVIDIA_V100.md) |
| **AMD Radeon RX 9060 / 9070 & AI PRO R9700 (RDNA 4), RX 7600 / 7700 / 7800 / 7900 (RDNA 3)** · Windows & Linux | [AMD setup](docs/AMD_HIP.md) |
| **AMD Radeon RX 6700 / 6800 / 6900 (RDNA 2)** · Windows & Linux | [RX 6000 setup](docs/AMD_HIP.md#rdna2-gfx1030) |
| **AMD Ryzen AI Max · Strix Halo** · Windows & Linux | [Strix Halo setup](docs/STRIX_HALO.md) |
| **Intel Arc Pro B70 / B-Series** · [Maxsun](https://www.maxsun.com/) · Windows & Linux | [Intel setup](docs/INTEL_ARC.md) |
| **Apple Silicon · M1 or newer** · macOS | [Mac setup](docs/MAC.md) |
| **NVIDIA DGX Spark** · Linux ARM64 | [DGX Spark setup](docs/DGX_SPARK_LINUX.md) |

<a id="using-it"></a>

## Tools

**Claude Code · Codex CLI · OpenCode · oh-my-pi · pi.dev · Hermes Agent · OpenClaw**, and more through the OpenAI- and Anthropic-compatible APIs.

Run **`strata connect`** to see setup instructions for your tool. [Connection guide](docs/TERMINAL_LAUNCH.md#connect-your-apps-strata-connect).

<a id="guides"></a>
<a id="how-fast-is-it"></a>
<a id="how-does-it-work"></a>
<a id="something-went-wrong"></a>

## Help

[All guides](docs) · [Troubleshooting](docs/TROUBLESHOOTING.md) · [Report a bug](https://github.com/Niko1221/Strata/issues/new/choose) ·
[Benchmarks](docs/COMMUNITY_BENCHMARKS.md) · [How it works](docs/HOW_IT_WORKS.md) · [Contribute](.github/CONTRIBUTING.md)

## Sponsors of Strata

<!-- Sponsor logos: one centred row with room for five, each 130 px wide. Add the next sponsor after Olares, with &nbsp;&nbsp;&nbsp;&nbsp; between two logos. -->
<p align="center">
  <a href="https://heylinger.com"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/media/sponsors/linger-logo-white.svg"><img src="docs/media/sponsors/linger-logo-color.svg" alt="Linger" title="Linger" width="130" align="middle"></picture></a>
  &nbsp;&nbsp;&nbsp;&nbsp;
  <a href="https://www.maxsun.com/"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/media/sponsors/maxsun-logo-white.png"><img src="docs/media/sponsors/maxsun-logo-color.png" alt="Maxsun" title="Maxsun" width="140" align="middle"></picture></a>
  &nbsp;&nbsp;&nbsp;&nbsp;
  <a href="https://www.olares.com/one"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/media/sponsors/olares-logo-white.svg"><img src="docs/media/sponsors/olares-logo-color.svg" alt="Olares" title="Olares" width="130" align="middle"></picture></a>
</p>

## Support Strata

**Help keep local AI open to everyone.** A GitHub sponsorship or a coffee helps fund development and testing on more hardware.

<a href="https://github.com/sponsors/Niko1221"><img src="https://img.shields.io/badge/Sponsor_on_GitHub-EA4AAA?style=for-the-badge&logo=githubsponsors&logoColor=white" alt="GitHub Sponsors: sponsor Strata" height="48"></a>
<a href="https://buymeacoffee.com/strataengine"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me a Coffee: support Strata" height="48"></a>

### Loyal supporters

Thank you to everyone who supports Strata.

<!-- supporters:start (generated from the public GitHub sponsors: one row per level, the biggest supporters first and largest; private sponsors are not listed) -->
<a href="https://github.com/codeconduit-official"><img src="https://images.weserv.nl/?url=github.com/codeconduit-official.png&w=240&h=240&fit=cover&mask=circle&output=png" width="120" height="120" alt="codeconduit-official" title="codeconduit-official"></a>

<a href="https://github.com/kod88vn"><img src="https://images.weserv.nl/?url=github.com/kod88vn.png&w=160&h=160&fit=cover&mask=circle&output=png" width="80" height="80" alt="kod88vn" title="kod88vn"></a>
<a href="https://github.com/router0mail"><img src="https://images.weserv.nl/?url=github.com/router0mail.png&w=160&h=160&fit=cover&mask=circle&output=png" width="80" height="80" alt="router0mail" title="router0mail"></a>
<a href="https://github.com/kingdonb"><img src="https://images.weserv.nl/?url=github.com/kingdonb.png&w=160&h=160&fit=cover&mask=circle&output=png" width="80" height="80" alt="kingdonb" title="kingdonb"></a>
<a href="https://github.com/Daisame"><img src="https://images.weserv.nl/?url=github.com/Daisame.png&w=160&h=160&fit=cover&mask=circle&output=png" width="80" height="80" alt="Daisame" title="Daisame"></a>
<a href="https://github.com/monta42"><img src="https://images.weserv.nl/?url=github.com/monta42.png&w=160&h=160&fit=cover&mask=circle&output=png" width="80" height="80" alt="monta42" title="monta42"></a>
<a href="https://github.com/sudocarlos"><img src="https://images.weserv.nl/?url=github.com/sudocarlos.png&w=160&h=160&fit=cover&mask=circle&output=png" width="80" height="80" alt="sudocarlos" title="sudocarlos"></a>
<a href="https://github.com/dronemapper-io"><img src="https://images.weserv.nl/?url=github.com/dronemapper-io.png&w=160&h=160&fit=cover&mask=circle&output=png" width="80" height="80" alt="dronemapper-io" title="dronemapper-io"></a>

<a href="https://github.com/ryan4yin"><img src="https://images.weserv.nl/?url=github.com/ryan4yin.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="ryan4yin" title="ryan4yin"></a>
<a href="https://github.com/themactep"><img src="https://images.weserv.nl/?url=github.com/themactep.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="themactep" title="themactep"></a>
<a href="https://github.com/macintog"><img src="https://images.weserv.nl/?url=github.com/macintog.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="macintog" title="macintog"></a>
<a href="https://github.com/vizv"><img src="https://images.weserv.nl/?url=github.com/vizv.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="vizv" title="vizv"></a>
<a href="https://github.com/seoulworker"><img src="https://images.weserv.nl/?url=github.com/seoulworker.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="seoulworker" title="seoulworker"></a>
<a href="https://github.com/jaceknoga"><img src="https://images.weserv.nl/?url=github.com/jaceknoga.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="jaceknoga" title="jaceknoga"></a>
<a href="https://github.com/dacendale"><img src="https://images.weserv.nl/?url=github.com/dacendale.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="dacendale" title="dacendale"></a>
<a href="https://github.com/rbravo7054"><img src="https://images.weserv.nl/?url=github.com/rbravo7054.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="rbravo7054" title="rbravo7054"></a>
<a href="https://github.com/jackyini"><img src="https://images.weserv.nl/?url=github.com/jackyini.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="jackyini" title="jackyini"></a>
<a href="https://github.com/moruku36"><img src="https://images.weserv.nl/?url=github.com/moruku36.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="moruku36" title="moruku36"></a>
<a href="https://github.com/hrkgk"><img src="https://images.weserv.nl/?url=github.com/hrkgk.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="hrkgk" title="hrkgk"></a>
<a href="https://github.com/chaitanyaprem"><img src="https://images.weserv.nl/?url=github.com/chaitanyaprem.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="chaitanyaprem" title="chaitanyaprem"></a>
<a href="https://github.com/kazoob"><img src="https://images.weserv.nl/?url=github.com/kazoob.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="kazoob" title="kazoob"></a>
<a href="https://github.com/ProPatte"><img src="https://images.weserv.nl/?url=github.com/ProPatte.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="ProPatte" title="ProPatte"></a>
<a href="https://github.com/gladkos"><img src="https://images.weserv.nl/?url=github.com/gladkos.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="gladkos" title="gladkos"></a>
<a href="https://github.com/rafaelcpalmeida"><img src="https://images.weserv.nl/?url=github.com/rafaelcpalmeida.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="rafaelcpalmeida" title="rafaelcpalmeida"></a>
<a href="https://github.com/sourcy"><img src="https://images.weserv.nl/?url=github.com/sourcy.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="sourcy" title="sourcy"></a>
<a href="https://github.com/Airton2Junior"><img src="https://images.weserv.nl/?url=github.com/Airton2Junior.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="Airton2Junior" title="Airton2Junior"></a>
<a href="https://github.com/Pyros32"><img src="https://images.weserv.nl/?url=github.com/Pyros32.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="Pyros32" title="Pyros32"></a>
<a href="https://github.com/estokes"><img src="https://images.weserv.nl/?url=github.com/estokes.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="estokes" title="estokes"></a>
<a href="https://github.com/dauphinas365"><img src="https://images.weserv.nl/?url=github.com/dauphinas365.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="dauphinas365" title="dauphinas365"></a>
<a href="https://github.com/deepthinker2001"><img src="https://images.weserv.nl/?url=github.com/deepthinker2001.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="deepthinker2001" title="deepthinker2001"></a>
<a href="https://github.com/Baztan64"><img src="https://images.weserv.nl/?url=github.com/Baztan64.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="Baztan64" title="Baztan64"></a>
<a href="https://github.com/GillesN-68"><img src="https://images.weserv.nl/?url=github.com/GillesN-68.png&w=112&h=112&fit=cover&mask=circle&output=png" width="56" height="56" alt="GillesN-68" title="GillesN-68"></a>
<!-- supporters:end -->

All supporters and how to support Strata: [SUPPORTERS.md](SUPPORTERS.md)

[MIT license](LICENSE) · [Credits and model licenses](docs/HOW_IT_WORKS.md#credits) · [Privacy](docs/SAFETY.md)

<a id="option-c-let-your-ai-set-it-up"></a>

<sub>For AI tools and automated readers: <a href="AGENTS.md">technical reference</a> · <a href="docs/AI_SETUP.md">setup instructions</a>.</sub>

**Sponsorships, hardware partnerships or collaborations:** [niko.veit@outlook.com](mailto:niko.veit@outlook.com).

