# B1 记录实验：从一个 Step 到一行 ROOT 数据

**一个 6 MeV 的 γ，在某步结束时只剩 4.149615 MeV。这一步在材料中沉积了多少能量？**

只凭这两个数无法判断。这个仓库用真实的输运记录，让你同时看到初级粒子、次级粒子和事例总和。先在本地打开[第一课](lessons/0001-step-to-event.html)（下载或 clone 后用浏览器打开，不依赖网络），再看[字段速查](reference/recording.html)。

- `b1-original`：Geant4 **v10.6.3** 的 [examples/basic/B1](https://github.com/Geant4/geant4/tree/744cc458c4a23a04ef068fcafb7b238b9f9259de/examples/basic/B1) 与 LICENSE。上游 commit `744cc458c4a23a04ef068fcafb7b238b9f9259de`，B1 目录的 Git tree 为 `84bd8244af1423113480133c90ccf14687585d8d`。这是对照组，原例统计剂量，不写这里的两棵树。
- `main`：独立的教学改版 **B1 Recording Lab**。保留几何、初级粒子发生器、QBBC 和原有剂量统计，新增 ROOT 记录、回读与练习。`B1/README` 和 `exampleB1.out` 仍是上游原件，本页描述改版。

## 运行与核对

先配置好 Geant4 环境及其物理数据集。实测为 Linux arm64、Geant4 10.6.3 **串行**、CMake 3.16.3、GCC 9.4、Python 3.10 与 ROOT 6.26/14。写文件使用 Geant4 自带的 ROOT 后端；运行 `check.py` 需要 PyROOT。多线程合并和其他版本未实测。

在仓库根目录执行：

```bash
cmake -S B1 -B build -DWITH_GEANT4_UIVIS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
mkdir -p out
job=$(mktemp -d "$PWD/out/job.XXXXXXXX")
(cd "$job" && ../../build/exampleB1 ../../macros/record.mac)
python3 analysis/check.py "$job/b1_run0.root" --events 1000 --show 14
```

如果已经缓存了带 Geant4 和 PyROOT 的 Docker 镜像，可改用 `./scripts/run-docker.sh --show 14`。脚本默认使用已验证的 arm64 镜像摘要，可用 `B1_IMAGE` 指定兼容镜像。脚本不拉取镜像，不联网，每次生成新的 `out/job.*`，编译目录随容器退出而移除。

[`record.mac`](macros/record.mac) 固定起始种子，每个事件发射一个 6 MeV γ。下面是一次运行的回读结果，不是跨版本的参考常量：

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

447 个事件没有计分步，389 个有步但没沉积，164 个有正沉积。全部事件的平均沉积为 0.422450 MeV；只在正沉积事件上平均则为 2.575916 MeV。两者回答不同的问题。相同环境、相同宏下，原版和改版打印的累积剂量均为 39.0875 picoGy。

## 从哪里开始读

```bash
git diff b1-original..main -- B1/src B1/include
```

1. [DetectorConstruction](B1/src/B1DetectorConstruction.cc#L179) 选 **Shape2**，材料为 `G4_BONE_COMPACT_ICRU`。在 [SteppingAction](B1/src/B1SteppingAction.cc#L69-L95) 里按 pre-step 所在逻辑体筛选。只记录体内步，但不丢掉 `edep == 0` 的步，也不排除次级粒子。
2. [EventAction](B1/src/B1EventAction.cc#L54-L76) 在事件开始清零；每次 [AddEdep](B1/include/B1EventAction.hh#L50) 累加本步沉积并数步；结束时无条件写一行事件记录，再交给原版的剂量统计。
3. [RunAction](B1/src/B1RunAction.cc#L69-L130) 构造时定义表和列，run 开始时打开文件，结束时写出并关闭。`FillNtupleDColumn(表号, 列号, 值)` 填一列，`AddNtupleRow(表号)` 提交一行。表号见 [B1Analysis.hh](B1/include/B1Analysis.hh)。

| TTree | 一行是什么 | 字段（按列号从 0 排列） |
|---|---|---|
| `events` | 一个事例，即便没有计分步 | `run_id, event_id, n_steps, edep_MeV` |
| `steps` | Shape2 内的一步 | `run_id, event_id, track_id, parent_id, step_no, pdg, pre_ke_MeV, post_ke_MeV, edep_MeV` |

能量以 MeV 为单位，类型是 `Double_t`，其余为 `Int_t`。`step_no` 是该径迹从起点算的步号，所以表中第一步未必编号 1。`parent_id == 0` 表示初级粒子；只选了一个体积，母径迹本身未必在表里。一个 Step 不自动等同于一个探测器读出 hit。

## 亲手追一笔能量

这次回读中，Event 14 有 6 个计分步。γ 的两步都没有局部沉积。它的动能减少了 1.850385 MeV，正好对应次级电子的初始动能。电子分四步沉积了这笔能量。把所有粒子的 `pre_ke_MeV - post_ke_MeV` 相加会得到 3.700770 MeV，把同一笔能量算了两遍。要读的是 `G4Step::GetTotalEnergyDeposit()`；见 [Geant4 Tracking 说明](https://geant4.web.cern.ch/documentation/dev/bfad_html/ForApplicationDevelopers/TrackingAndPhysics/tracking.html)。

想从原版自己写一遍？在主仓库执行 `git worktree add -b practice ../b1-practice b1-original` 创建练习副本。先只写 `events` 的事件号和沉积，再加 `steps` 与 `n_steps`。可对照 [官方 B4 的建表和文件管理](https://raw.githubusercontent.com/Geant4/geant4/v10.6.3/examples/basic/B4/B4a/src/B4RunAction.cc) 与 [Analysis Manager 手册](https://geant4.web.cern.ch/documentation/dev/bfad_html/ForApplicationDevelopers/Analysis/managers.html)；手册针对较新版本，以实际安装的头文件为准。

**练习：** 在 `events` 末尾加一个 `n_positive`，统计本事件中正沉积步的个数。不要提前过滤零沉积步。先预测 Event 0、3、14 的三个答案，再从 `steps` 独立重数。

## 检查器能证明什么

[check.py](analysis/check.py) 按 `(run_id, event_id)` 分组，而不假定行序。检查事件集合、重复步键、孤立步、步数、能量有效性和 `sum(steps.edep_MeV) ≈ events.edep_MeV`（相对容差 1e-12，绝对容差 1e-12 MeV）。无计分步的事件按空和 0 处理。它检查的是**记录一致性**，无法识别两张表同时选错体积、共同漏掉某类粒子或用错同一单位。它也不是对整个事例能量守恒的证明。

同一个进程里的两个 run 分文件写入。以下测试在第二轮切到 geantino，检查事件编号重置和零沉积。不同进程可能重复使用 run 编号，避免共用输出目录，合并作业时另加 `job_id`。

```bash
pair=$(mktemp -d "$PWD/out/pair.XXXXXXXX")
(cd "$pair" && ../../build/exampleB1 ../../macros/two_runs.mac)
python3 analysis/check.py "$pair/b1_run0.root" --events 100 --run 0
python3 analysis/check.py "$pair/b1_run1.root" --events 40 --run 1
```

## 来源与许可

This product includes software developed by Members of the Geant4 Collaboration ( http://cern.ch/geant4 ).

上游版权及完整许可见 [LICENSE](LICENSE)。本教学改版独立维护，不代表 Geant4 Collaboration，也未获其背书。
