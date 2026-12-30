# Geant4 B1 记录实验：从 Step / Pre-Post 到 ROOT

这个仓库拿官方 Geant4 B1 示例当底子，围绕高能物理模拟里最常踩坑的记录问题做最小改造：怎么区分 `PreStepPoint` 与 `PostStepPoint`、怎么同时写出 HEP 常用的事件级 `std::vector` 分支和逐步过程表、怎么用 enum 锁死列号，以及怎么用 PyROOT 实读和交叉核对。

- `b1-original`：原封不动的 Geant4 **v10.6.3** [examples/basic/B1](https://github.com/Geant4/geant4/tree/744cc458c4a23a04ef068fcafb7b238b9f9259de/examples/basic/B1) 与 LICENSE（上游 commit `744cc458c4a23a04ef068fcafb7b238b9f9259de`，`B1` 目录 Git tree 为 `84bd8244af1423113480133c90ccf14687585d8d`）。原版只打印整轮累积剂量，不写 ROOT。
- `main`：教学改版 **B1 Recording Lab**。保留原版几何、粒子枪、QBBC 物理列表和剂量统计，新增带 Pre/Post 状态、坐标、时间、物理过程名和事件级 `std::vector` 分支的 ROOT 输出，以及增量构建脚本、校验器 `check.py`、探索脚本 `explore.py` 和离线 HTML 对照页（[第一课](lessons/0001-step-to-event.html)、[字段与 Pre/Post 速查](reference/recording.html)）。`B1/README` 与 `exampleB1.out` 仍是上游原件，改版说明以本页为准。

## 四步实战路线

1. **Step / Pre-Post / Process & Vector TTree（当前已完成）**：补齐 `(x, y, z, t)`、`G4StepStatus` 边界标志、过程名 `process` / `creator` 和 `events` 的 `std::vector` 分支，拆清 `edep ≠ ΔKE` 与 `Transportation` 步连续沉积的坑。
2. **TrackingAction + TrackInformation**：在径迹创建时把主粒子/祖先 ID 一路透传下去，解决只录敏感体积时 `parent_id` 断链的问题。
3. **SensitiveDetector + Hit + HitsCollection**：把 B1 从 `UserSteppingAction` 重构成真实探测器模拟使用的 SD/Hit 解耦架构。
4. **实验源码对照**：拿着前三步的骨架，直接拆解实际实验（如硅条 tracker 模拟）里的 SD、Hit、MCParticle 与 ROOT 落盘实现。

## 编译、运行与探索（支持增量构建）

当前实测环境为 Linux arm64、Geant4 10.6.3 **串行**、CMake 3.16.3、GCC 9.4、Python 3.10 与 ROOT 6.26/14。写文件用 Geant4 自带的 ROOT 后端，运行分析脚本需要 PyROOT。多线程合并和其他版本未实测，代码里未保留未经测试的 MT 死分支。

本机已有带 Geant4 和 PyROOT 的 Docker 镜像缓存时，直接跑：

```bash
./scripts/run-docker.sh --explore --show 14
```

脚本把编译目录持久化在本地 `build-docker/`（已 gitignore），改完 C++ 重跑只需增量编译 1–2 秒；需要清缓存重配时加 `--clean`。每次运行仍生成独立的 `out/job.*` 目录，全程不拉取镜像、不联网（可用 `B1_IMAGE` 指定兼容镜像）。

原生 Geant4 环境下在仓库根目录执行：

```bash
cmake -S B1 -B build -DWITH_GEANT4_UIVIS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
mkdir -p out
job=$(mktemp -d "$PWD/out/job.XXXXXXXX")
(cd "$job" && ../../build/exampleB1 ../../macros/record.mac)
python3 analysis/check.py "$job/b1_run0.root" --events 1000 --show 14
python3 analysis/explore.py "$job/b1_run0.root" --event 14
```

[`macros/record.mac`](macros/record.mac) 固定了初始随机种子，每个 Event 打一个 6 MeV γ。下面是一次实测的 `explore.py` 输出（换环境或版本后具体数值可能变化）：

```text
=== Run summary: b1_run0.root ===
Events: 1000  (no_step=447, crossed_zero_edep=389, positive_edep=164)
Geometric acceptance (n_steps > 0): 55.3%
Mean edep (all 1000 events): 0.422450 MeV
Mean edep (only 164 positive events): 2.575916 MeV
Total edep across run: 422.450292 MeV  |  Naive sum(Pre-KE - Post-KE): 881.505827 MeV (2.09x)
Boundary steps inside Shape2: pre=GeomBnd 608, post=GeomBnd 610
Top PostStep processes: eIoni=810, Transportation=610, compt=304, msc=106, phot=48, eBrem=46, conv=16, annihil=14
Track creators:         compt=770, primary=688, eBrem=169, conv=141, annihil=104, phot=48, eIoni=43

=== O(1) vector read via events.GetEntry(14) ===
run=0 event=14 n_steps=6 edep=1.850385 MeV  len(step_edep_MeV)=6
step_pdg:      [22, 22, 11, 11, 11, 11]
step_pre_z_mm: [40.0, 71.63, 71.63, 73.41, 74.2, 74.33]
step_edep_MeV: [0.0, 0.0, 0.84042, 0.477176, 0.404638, 0.128151]

=== Detailed Pre/Post trace from `steps` for Event 14 ===
Trk.Stp  Par Pdg    Creator    z(mm) Pre->Post    t(ns) KE(MeV) Pre->Post         edep  Pre->Post status : process
1.2        0 gamma  primary     40.00 ->  71.63   0.634  6.00000 ->  4.14961  0.000000  GeomBnd->PostStep : compt
1.3        0 gamma  primary     71.63 -> 100.00   0.739  4.14961 ->  4.14961  0.000000  PostStep->GeomBnd : Transportation
2.1        1 e-     compt       71.63 ->  73.41   0.739  1.85039 ->  1.00997  0.840420  Undef->AlongStep : eIoni
2.2        1 e-     compt       73.41 ->  74.20   0.746  1.00997 ->  0.53279  0.477176  AlongStep->AlongStep : eIoni
2.3        1 e-     compt       74.20 ->  74.33   0.750  0.53279 ->  0.12815  0.404638  AlongStep->AlongStep : eIoni
2.4        1 e-     compt       74.33 ->  74.38   0.753  0.12815 ->  0.00000  0.128151  AlongStep->AlongStep : eIoni
```

相同环境和宏文件下，原版与改版打印的累积剂量完全一致，都是 `39.0875 picoGy`。

## 改了哪些代码，为什么同时写两棵树

```bash
git diff b1-original..main -- B1/src B1/include
```

1. [B1Analysis.hh](B1/include/B1Analysis.hh) 用 `EventCol`、`StepCol` 枚举替代裸列号，并定义绑定到 `events` 的 `EventStepVectors`。建表时 [B1RunAction.cc](B1/src/B1RunAction.cc#L72-L111) 对每一列都做索引断言，列顺序只要写错就会立刻抛异常。
2. [B1EventAction.cc](B1/src/B1EventAction.cc#L55-L95) 在 `BeginOfEventAction` 清空标量和 `std::vector` 缓冲区，在 `RecordStep` 累加能量并 push 步数据，在 `EndOfEventAction` 无条件写一行 `events`（没进过 Shape2 的事例写空 vector，保住总事例数分母），再交给原版剂量统计。
3. [B1SteppingAction.cc](B1/src/B1SteppingAction.cc#L75-L122) 按 `PreStepPoint` 所在逻辑体筛选 **Shape2**（[B1DetectorConstruction.cc](B1/src/B1DetectorConstruction.cc#L179)，沿 z 占 40–100 mm），取出 Pre/Post 位置、全局时间、状态码、`PostStepPoint->GetProcessDefinedStep()` 和 `track->GetCreatorProcess()`，同步写入 `events` 缓冲区和 `steps`。

| TTree | 一行对应什么 | 用途与结构 |
|---|---|---|
| `events` | 一个 Event（零步事例也留一行） | 4 个标量 + 8 个 `std::vector` 分支；HEP 常见单树形态，支持 `events.GetEntry(id)` O(1) 读整个事例 |
| `steps` | Shape2 内的一个 Step | 20 列平铺表，含 `Pre/Post` 坐标、状态码和 `process` / `creator` 字符串列（`G4RootAnalysisManager` 不支持 `vector<string>`） |

把记录逻辑放进 `UserSteppingAction` 只是第一阶段的过渡写法；实际探测器模拟（如硅条 tracker）会把敏感体积和读出解耦到 `G4VSensitiveDetector` + `G4VHit` + `G4THitsCollection`。字段定义与 `Pre/Post` 取值对照见 [reference/recording.html](reference/recording.html)。

## 三个必须亲眼看懂的物理/API 细节

- **为什么 `edep ≠ Pre-KE - Post-KE`**：看 Event 14，初级 γ 在 `z = 71.63 mm` 发生 `compt`，动能少了 1.850385 MeV 但 `edep = 0`，紧接着诞生的次级电子分四步 `eIoni` 沉完这笔能量。全样本 1,000 个事例把 `ΔKE` 盲加起来会算出 881.51 MeV，是真实沉积 422.45 MeV 的 **2.09 倍**。局部沉积只能读 `G4Step::GetTotalEnergyDeposit()`（见 [Geant4 Tracking 文档](https://geant4.web.cern.ch/documentation/dev/bfad_html/ForApplicationDevelopers/TrackingAndPhysics/tracking.html)）。
- **为什么绝不能按过程名跳过 `Transportation`**：跑 `./scripts/run-docker.sh --explore --show 124` 看 Event 124，次级电子在 `z = 96.15 mm` 诞生后直接穿出后表面（`100.00 mm`），`PostStepPoint` 的限步过程报的是 `Transportation`（`GeomBnd`），但沿途连续电离还是留了 `1.142857 MeV`。薄探测器里绝大多数穿越步都是这样。
- **为什么新径迹第 1 步的 `pre_status` 是 `7 (Undef)` 而不是 `1 (GeomBnd)`**：从外面穿进 Shape2 的粒子 `pre_status == 1`，但在 Shape2 内部由 `compt` 现生成的电子第 1 步没有前一步边界，状态码是 `fUndefined`。

## 动手练习

想从原版自己重写一遍，可以用 `git worktree add -b practice ../b1-practice b1-original` 拉一个干净目录，建表写法可对照 [官方同版 B4 示例](https://raw.githubusercontent.com/Geant4/geant4/v10.6.3/examples/basic/B4/B4a/src/B4RunAction.cc) 和 [Analysis Manager 手册](https://geant4.web.cern.ch/documentation/dev/bfad_html/ForApplicationDevelopers/Analysis/managers.html)。直接在当前分支练手推荐这两道：

1. 在 `B1Analysis.hh` 的 `StepCol` 末尾加一列 `kStNonIonMeV`，记录 `step->GetNonIonizingEnergyDeposit() / MeV`，改完跑 `./scripts/run-docker.sh --explore` 验证增量编译与输出。
2. 用 PyROOT 读取 `out/b1_run0.root`，按 `pre_status == 1` 和 `post_status == 1` 统计进出 Shape2 的光子与电子数，并打印 Event 124 次级电子穿出后表面时的 `(post_x_mm, post_y_mm, post_z_mm)`。

## check.py 查什么，以及查不出什么

[check.py](analysis/check.py) 不依赖行序，按 `(run_id, event_id)` 核对三套数据的一致性：`events` 标量、`events` 里的 8 个 `std::vector` 分支、以及 `steps` 平铺表（检查事件号齐全、无重复 `(track_id, step_no)` 或孤立步、状态码与过程名合法、vector 与平铺表逐元素一致、`sum(edep_MeV)` 差值在 `1e-12` 内）。它验证的是自洽性，抓不出两张表一起选错逻辑体或统一用错单位的 bug，也不是全事例能量守恒证明。

同一进程连续跑多个 Run 时，每个 Run 单独建文件、事件号归零、vector 缓冲区重置。用 `two_runs.mac`（100 个 γ + 40 个 geantino）验证多 Run：

```bash
pair=$(mktemp -d "$PWD/out/pair.XXXXXXXX")
(cd "$pair" && ../../build/exampleB1 ../../macros/two_runs.mac)
python3 analysis/check.py "$pair/b1_run0.root" --events 100 --run 0
python3 analysis/check.py "$pair/b1_run1.root" --events 40 --run 1
```

## 来源与许可

This product includes software developed by Members of the Geant4 Collaboration ( http://cern.ch/geant4 ).

上游版权及完整许可见 [LICENSE](LICENSE)。本教学改版独立维护，不代表 Geant4 Collaboration，也未获其背书。
