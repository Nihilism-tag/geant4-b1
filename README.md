# Geant4 B1 记录实验：从 Step 到 ROOT

这个仓库拿官方 Geant4 B1 示例当底子，演示怎么把 Step 级和 Event 级的模拟信息写进 ROOT 文件，再用 PyROOT 逐事例核对。clone 到本地后，用浏览器直接打开 [第一课](lessons/0001-step-to-event.html)（离线可用）和 [字段速查](reference/recording.html) 就能对照数据看。

仓库保留了两个对照版本：

- `b1-original`：原封不动的 Geant4 **v10.6.3** [examples/basic/B1](https://github.com/Geant4/geant4/tree/744cc458c4a23a04ef068fcafb7b238b9f9259de/examples/basic/B1) 与 LICENSE。上游 commit 是 `744cc458c4a23a04ef068fcafb7b238b9f9259de`，`B1` 目录的 Git tree 为 `84bd8244af1423113480133c90ccf14687585d8d`。原版只算整个 Run 的累积剂量，不输出这里的两棵 TTree。
- `main`：独立的教学改版 **B1 Recording Lab**。保留原版几何、粒子枪、QBBC 物理列表和剂量统计，加上 ROOT 输出、校验脚本和中文教程。`B1/README` 与 `exampleB1.out` 仍是上游原件，改版说明以本页为准。

## 编译、运行与回读核对

先配好 Geant4 环境及其物理数据集。当前实测环境为 Linux arm64、Geant4 10.6.3 **串行**、CMake 3.16.3、GCC 9.4、Python 3.10 与 ROOT 6.26/14。写文件用 Geant4 自带的 ROOT 后端，跑 `check.py` 需要 PyROOT，多线程合并和其他版本暂未实测。

在仓库根目录执行：

```bash
cmake -S B1 -B build -DWITH_GEANT4_UIVIS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
mkdir -p out
job=$(mktemp -d "$PWD/out/job.XXXXXXXX")
(cd "$job" && ../../build/exampleB1 ../../macros/record.mac)
python3 analysis/check.py "$job/b1_run0.root" --events 1000 --show 14
```

本机已有带 Geant4 和 PyROOT 的 Docker 镜像缓存时，可以直接跑 `./scripts/run-docker.sh --show 14`。脚本默认用已验证的 arm64 镜像摘要（可用 `B1_IMAGE` 换兼容镜像），不拉取镜像也不联网，每次生成新的 `out/job.*`，容器退出后临时编译目录自动清理。

[`macros/record.mac`](macros/record.mac) 固定了初始随机种子，每个 Event 打一个 6 MeV γ。下面是一次实测回读输出（换环境或版本后具体数值可能变化）：

```text
track=1 parent=0 step=2 pdg=22 K=6->4.14961485 edep=0 MeV
track=1 parent=0 step=3 pdg=22 K=4.14961485->4.14961485 edep=0 MeV
track=2 parent=1 step=1 pdg=11 K=1.85038515->1.00996524 edep=0.840419903 MeV
track=2 parent=1 step=2 pdg=11 K=1.00996524->0.532788938 edep=0.477176304 MeV
track=2 parent=1 step=3 pdg=11 K=0.532788938->0.128150687 edep=0.404638251 MeV
track=2 parent=1 step=4 pdg=11 K=0.128150687->0 edep=0.128150687 MeV
(0, 14): n_steps=6, sum=1.85038514518, event=1.85038514518 MeV
PASS run=0 events=1000 steps=1963 no_step=447 steps_but_zero=389 positive=164 sum_MeV=422.450292015 max_abs_diff_MeV=1.77636e-15
```

这 1,000 个事例里，447 个全程没进 Shape2，389 个穿过去了但没沉积，只有 164 个留下了正沉积。按全部 1,000 个事例算平均沉积是 0.422450 MeV，只拿这 164 个有信号的算平均会跳到 2.575916 MeV——丢掉零事例会直接把分母算歪。相同环境和宏文件下，原版和改版打印的累积剂量完全一致，都是 39.0875 picoGy。

## 改了哪些代码

```bash
git diff b1-original..main -- B1/src B1/include
```

1. [B1DetectorConstruction.cc](B1/src/B1DetectorConstruction.cc#L179) 把 `fScoringVolume` 指到 **Shape2**（材料 `G4_BONE_COMPACT_ICRU`）。[B1SteppingAction.cc](B1/src/B1SteppingAction.cc#L69-L95) 据此按 `PreStepPoint` 所在逻辑体筛选，只要落在 Shape2 内就记进 `steps`，次级粒子和 `edep == 0` 的步都不丢。
2. [B1EventAction.cc](B1/src/B1EventAction.cc#L54-L76) 在每个 Event 开始时清零，每次 [AddEdep](B1/include/B1EventAction.hh#L50) 累加本步沉积并计数。Event 结束时不管有没有 Shape2 内的 Step 都写一行 `events`，再把总沉积交给原版的剂量统计。
3. [B1RunAction.cc](B1/src/B1RunAction.cc#L69-L130) 在构造函数里定义两张 Ntuple 和各列，Run 开始时打开文件，结束时统一写出并关闭。`FillNtuple*Column(表号, 列号, 数值)` 填列，`AddNtupleRow(表号)` 提交当前行，表号常量在 [B1Analysis.hh](B1/include/B1Analysis.hh)。

| TTree | 一行对应什么 | 字段（按列号从 0 排列） |
|---|---|---|
| `events` | 一个 Event，没进过 Shape2 也记一行 | `run_id, event_id, n_steps, edep_MeV` |
| `steps` | Shape2 内的一个 Step | `run_id, event_id, track_id, parent_id, step_no, pdg, pre_ke_MeV, post_ke_MeV, edep_MeV` |

能量列统一以 MeV 为单位、存 `Double_t`，其余列存 `Int_t`。`step_no` 是该 Track 从产生起累计的步号，所以 `steps` 里看到的第一步编号未必是 1。`parent_id == 0` 表示初级粒子；因为只录了 Shape2 里的步，次级粒子的父径迹未必出现在表里。此外，Step 只是蒙特卡洛输运的一步，不等同于探测器的单个 hit 或电子学读出。

## 跟着 Event 14 对一笔能量账

看上面打印出来的 Event 14：6 MeV 的初级 γ 在 Shape2 里走了两步，局部沉积都是 0，但第一步里它的动能掉了 1.850385 MeV。紧接着出现的次级电子（Track 2，`parent_id = 1`）初始动能正好就是 1.850385 MeV，随后分四步把这笔能量全沉在材料里。顺手拿所有步的 `pre_ke_MeV - post_ke_MeV` 相加会算出 3.700770 MeV，等于把同一笔能量算了两遍。统计局部沉积只能读 `G4Step::GetTotalEnergyDeposit()`（见 [Geant4 Tracking 文档](https://geant4.web.cern.ch/documentation/dev/bfad_html/ForApplicationDevelopers/TrackingAndPhysics/tracking.html)）。

想对照原版自己重写一遍，可以用 `git worktree add -b practice ../b1-practice b1-original` 拉一个干净的练习目录。先只写 `events` 里的事件号和沉积，跑通后再补 `steps` 与 `n_steps`。建表与开关文件的写法可对照 [官方同版 B4 示例](https://raw.githubusercontent.com/Geant4/geant4/v10.6.3/examples/basic/B4/B4a/src/B4RunAction.cc) 和 [Analysis Manager 手册](https://geant4.web.cern.ch/documentation/dev/bfad_html/ForApplicationDevelopers/Analysis/managers.html)（在线手册偏新，具体签名以本机头文件为准）。

**动手练习：** 给 `events` 末尾加一列 `n_positive`，统计每个 Event 中 `edep > 0` 的 Step 数，别提前把零沉积的 Step 过滤掉。动手前先心算 Event 0、3、14 的结果，改完再用 `steps` 独立重数验证。

## check.py 查什么，以及查不出什么

[check.py](analysis/check.py) 按 `(run_id, event_id)` 分组，不依赖行序。它会依次核对事件编号是否齐全、有无重复的 `(track_id, step_no)` 或孤立步、数值是否有限非负，以及按步求和的 `edep_MeV` 与 `events.edep_MeV` 之差是否在 `1e-12` 容差内（零步事例按 0 核对）。它验证的是两张表的**自洽性**：漏清零、漏写行、重复计数都能抓出来。两张表要是同时选错了逻辑体、共同漏掉某类粒子或统一用错单位，这个脚本不会报错，也不能拿来证明全事例能量守恒。

同一个进程里连续跑多个 Run 时，代码会按 Run 编号分别建文件。下面先跑 100 个 γ 再切到 40 个 geantino，验证多 Run 分文件、事件号重置和全零沉积。多进程并行跑作业时，每个进程都会从 Run 0 起算，别共用输出目录，并表时另加 `job_id`。

```bash
pair=$(mktemp -d "$PWD/out/pair.XXXXXXXX")
(cd "$pair" && ../../build/exampleB1 ../../macros/two_runs.mac)
python3 analysis/check.py "$pair/b1_run0.root" --events 100 --run 0
python3 analysis/check.py "$pair/b1_run1.root" --events 40 --run 1
```

## 来源与许可

This product includes software developed by Members of the Geant4 Collaboration ( http://cern.ch/geant4 ).

上游版权及完整许可见 [LICENSE](LICENSE)。本教学改版独立维护，不代表 Geant4 Collaboration，也未获其背书。
