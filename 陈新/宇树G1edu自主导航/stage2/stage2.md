# 阶段 2：让 G1 在 MuJoCo 中站立（从倒地到锁定姿态）

> 承接 stage1.md。stage1 已经把 MuJoCo 仿真窗口跑起来了，本阶段记录机器人**站不住、一直倒地**的排查与调试过程。
> 结论先行：通过采集真机站立角 → 改 `g1_test` → 加关键帧，机器人**关节被锁在站立角度、初始姿态也摆好了，但一放手仍然倒地**，说明光靠关节 PD 不足以维持平衡。

---

## c++ 仿真器 (simulate)

### 1. 依赖

```bash
sudo apt install libyaml-cpp-dev libspdlog-dev libboost-all-dev libglfw3-dev
```

#### unitree_sdk2：https://github.com/unitreerobotics/unitree_sdk2
推荐将 `unitree_sdk2` 安装在 `/opt/unitree_robotics` 路径下。
```bash
git clone https://github.com/unitreerobotics/unitree_sdk2.git
cd unitree_sdk2/
mkdir build
cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/opt/unitree_robotics
sudo make install
```


#### mujoco：https://github.com/google-deepmind/mujoco/releases

```
下载mujoco[安装包], 解压到 `~/.mujoco` 目录下;

cd unitree_mujoco/simulate/
ln -s ~/.mujoco/mujoco-3.3.6 mujoco
```

### 2. 编译 unitree_mujoco
```
cd unitree_mujoco/simulate/
mkdir build && cd build
cmake ..
make -j4
```

### 3. 测试:
运行：
```bash
./unitree_mujoco -r go2 -s scene_terrain.xml
```

**注：** mujoco可视化窗口加载了Go2,但是立刻闪退了

**排查原因：** CycloneDDS 的 iceoryx 共享内存冲突：终端里 source 了 ROS2（.bashrc 第 118 行自动执行），ROS2 的 CycloneDDS 默认启用共享内存；而 unitree_sdk2 自带的旧版 CycloneDDS（libddsc.so.0）也试图用共享内存，两者冲突导致断言。

**解决原理：** 通过 CycloneDDS 配置文件，关闭 iceoryx 共享内存传输

### 4. 解决方法：

1.在`unitree_mujoco/simulate`目录新建 CycloneDDS 配置文件`cyclonedds_noshm.xml`，写入配置关闭共享内存：
```bash
<?xml version="1.0" encoding="UTF-8"?>
<CycloneDDS xmlns="https://cdds.io/config">
  <Domain Id="any">
    <SharedMemory>
      <Enable>false</Enable>
    </SharedMemory>
  </Domain>
</CycloneDDS>
```

2.启动仿真前，通过环境变量`CYCLONEDDS_URI`指定该配置文件，让本次仿真进程的 CycloneDDS 加载这套禁用共享内存的规则：
```bash
cd ~/g1_nav_ws/src/unitree_mujoco/simulate/build

export CYCLONEDDS_URI=file:///home/yolo/g1_nav_ws/src/unitree_mujoco/simulate/cyclonedds_noshm.xml
./unitree_mujoco -r go2 -s scene_terrain.xml
```

**注：** 路径过长，加到 ~/.bashrc：

```bash
alias mujoco_sim='env -u LD_LIBRARY_PATH -u RMW_IMPLEMENTATION CYCLONEDDS_URI=file:///home/yolo/g1_nav_ws/src/unitree_mujoco/simulate/cyclonedds_noshm.xml /home/yolo/g1_nav_ws/src/unitree_mujoco/simulate/build/unitree_mujoco'

```

### G1 仿真

终端输入
```bash
mujoco_sim -r g1 -s scene_23dof.xml
```
在新的终端中运行：
```
env -u LD_LIBRARY_PATH -u RMW_IMPLEMENTATION \
  CYCLONEDDS_URI=file:///home/yolo/g1_nav_ws/src/unitree_mujoco/simulate/cyclonedds_noshm.xml \
  ~/g1_nav_ws/src/unitree_mujoco/simulate/build/test_g1

```
已添加的别名（~/.bashrc 第 130-131 行）

```bash

alias mujoco_sim='env -u LD_LIBRARY_PATH -u RMW_IMPLEMENTATION CYCLONEDDS_URI=file:///home/yolo/g1_nav_ws/src/unitree_mujoco/simulate/cyclonedds_noshm.xml /home/yolo/g1_nav_ws/src/unitree_mujoco/simulate/build/unitree_mujoco'
alias g1_test='env -u LD_LIBRARY_PATH -u RMW_IMPLEMENTATION CYCLONEDDS_URI=file:///home/yolo/g1_nav_ws/src/unitree_mujoco/simulate/cyclonedds_noshm.xml /home/yolo/g1_nav_ws/src/unitree_mujoco/simulate/build/test_g1'
```

**完整 G1 测试流程（只需两条命令）**

```bash
# 终端 1
source ~/.bashrc
mujoco_sim -r g1 -s scene_23dof.xml

# 终端 2
source ~/.bashrc
g1_test
```

**注：** 
mujoco窗口的机器人摔倒，解决方案如下

## 2.1 现象：窗口能开，机器人站不住

按 stage1 的方式启动仿真器：

```bash
source ~/.bashrc
mujoco_sim -r g1 -s scene_23dof.xml
```

窗口正常弹出、G1 模型加载成功，但机器人加载后**直接倒地**，无法保持站立。

初步判断：`scene_23dof.xml` 默认关节角不是站立姿态，且没有控制器给电机发指令，机器人自然站不住。

---

## 2.2 快速验证：官方虚拟挂带（先确认模型没问题）

`unitree_mujoco` 自带一个虚拟挂带，用弹簧力把机器人躯干吊在 `(0,0,3)`，防止摔倒，用来确认模型本身正常。

**第 1 步**：改 `simulate/config.yaml`（只需一次）

```yaml
enable_elastic_band: 1
```

**第 2 步**：正常启动仿真器

```bash
mujoco_sim -r g1 -s scene_23dof.xml
```

**第 3 步**：在 MuJoCo 窗口里用键盘控制吊带

| 按键 | 作用 |
|---|---|
| `9` | 开/关吊带 |
| `7` | 缩短吊带（机器人抬高） |
| `8` | 放长吊带（机器人降低） |
| `Backspace` | 重置仿真 |

刚打开时机器人可能吊在半空或晃动，按 `7` 慢慢收短提到接近站立高度，按 `8` 放低让脚接触地面，反复调到直立。

> 说明：挂带是"外力吊着"，不是真正的站立控制，只用于验证模型和场景没问题。

---

## 2.3 连接真机，采集站立关节角

要让机器人靠自己站住，需要先知道**物理上正确的站立角度**。最可靠的来源是真机站好时的关节角。

### 2.3.1 上机让机器人站立

```bash
ssh unitree@192.168.123.164
```

用遥控器 `L2 + ↑` 让真机 G1 正常起立。

### 2.3.2 采集脚本

脚本：`collect_stand_q.cpp`（已归档到 `资料/`）

订阅 `rt/lowstate`（domain 0，有线网卡），每 50 帧打印一次 29 个 `motor_state[i].q`：

```cpp
ChannelFactory::Instance()->Init(0, iface);   // domain 0，有线网卡
ChannelSubscriber<unitree_hg::msg::dds_::LowState_> sub("rt/lowstate");
// 每 50 帧打印 29 个 q
```

编译：

```bash
cd /home/yolo/g1_nav_ws/src/unitree_mujoco/Record
g++ -std=c++17 collect_stand_q.cpp -o collect_stand_q \
  -I/opt/unitree_robotics/include \
  -I/opt/unitree_robotics/include/ddscxx \
  -L/opt/unitree_robotics/lib \
  -lunitree_sdk2 -lddscxx -lddsc -lpthread \
  -Wl,-rpath,/opt/unitree_robotics/lib
```

运行（网卡按实际改，这里是 `enp2s0`）：

```bash
env -u LD_LIBRARY_PATH -u RMW_IMPLEMENTATION \
  CYCLONEDDS_URI=file:///home/yolo/g1_nav_ws/src/unitree_mujoco/simulate/cyclonedds_noshm.xml \
  ./collect_stand_q enp2s0 | tee ~/stand_q_raw.txt
```

### 2.3.3 采集到的 29 个站立角

```
-0.289837 -0.001602  0.000964  0.639346 -0.394338  0.013112 -0.300294
 0.011053 -0.012562  0.652070 -0.365800 -0.011245  0.000911  0.000091
-0.000309  0.286974  0.130029 -0.005848  0.980729  0.056913  0.016706
 0.025658  0.293518 -0.134056  0.017497  0.981724 -0.121220 -0.003392
-0.039943
```

关节顺序（`unitree_hg` 协议固定，共 29 个）：

| 索引 | 关节 | 数量 |
|---|---|---|
| 0-5 | 左腿：hip_pitch, hip_roll, hip_yaw, knee, ankle_pitch, ankle_roll | 6 |
| 6-11 | 右腿：同样 6 个 | 6 |
| 12-14 | 腰：waist_yaw, waist_roll, waist_pitch | 3 |
| 15-21 | 左臂：shoulder_pitch/roll/yaw, elbow, wrist_roll/pitch/yaw | 7 |
| 22-28 | 右臂：同样 7 个 | 7 |

> 注意：`scene_23dof.xml` 只有 23 个执行器（没有手腕的 6 个），索引 23-28 可能不存在；`scene_29dof.xml` 才全覆盖。采集顺序必须和这个一致，否则关节角会错位。

---

## 2.4 计算正确的 pelvis 高度

膝盖是弯的（`knee ≈ 0.64 rad`），所以 pelvis 高度不能用 MJCF 默认值 `0.793`，否则脚会穿地弹飞或悬空掉落。

脚本：`calc_pelvis_height.py`（已归档到 `资料/`）

把关节设成站立角后做正向运动学，读出脚底 geom 的最低 z：

```bash
python3 ~/g1_nav_ws/src/unitree_mujoco/Record/calc_pelvis_height.py
```

输出：

```
left_ankle_roll_link: geomadr=13, geomnum=5
  geom[13]: z=-0.737576 ...
right_ankle_roll_link: geomadr=28, geomnum=5
  geom[28]: z=-0.737120 ...
```

结果：pelvis 高度 ≈ `0.7572 + 0.005 = 0.762 m`（脚底留 5mm 余量）。

---

## 2.5 修改 g1_test.cpp：把纯力矩换成位置 PD

**核心原理**：bridge 收到 `LowCmd` 后，实际作用到 MuJoCo 的力矩是

```
mj_data.ctrl[i] = tau + kp × (q目标 - q当前) + kd × (dq目标 - dq当前)
```

所以只要给每个关节设"站立目标角 + 合适的 kp/kd"，关节就会像弹簧一样被拉到目标角度。原来 `tau=1.0` 那种纯力矩推不动人形机器人。

修改内容（文件 `simulate/src/test_g1.cpp`，已归档为 `资料/test_g1.cpp`）：

1. 把采集的 29 个站立角填进 `STAND_Q[]`
2. 加 `KP=100`、`KD=5`
3. 把 `tau=1.0` 改成 PD 控制（填 `q` / `kp` / `kd`）
4. DDS 初始化保持 domain 1、`lo` 网卡、`unitree_hg` IDL、`crc=0`（仿真器不校验 CRC）

重新编译：

```bash
cd ~/g1_nav_ws/src/unitree_mujoco/simulate/build
make -j4 test_g1
```

DDS 初始化、订阅 `rt/lowstate`、发布 `rt/lowcmd`、别名 `g1_test` 都不用动。

---

## 2.6 让机器人一开始就摆成站立姿态

只靠 PD 从倒地状态拉起来很难，所以再给 MJCF 加一个"站立关键帧"，让仿真器启动时直接是站立姿势。

### 2.6.1 在 g1_29dof.xml 里加 keyframe

在 `</mujoco>` 之前加（文件 `unitree_robots/g1/g1_29dof.xml`，已归档为 `资料/g1_29dof.xml`）：

```xml
<keyframe>
  <key name="stand"
    qpos="0 0 0.762 1 0 0 0  [29个站立角]"
    qvel="0 0 0 0 0 0  [29个0]"
    ctrl="[29个站立角]"/>
</keyframe>
```

`qpos` 前 7 个是 `x y z qw qx qy qz`，后 29 个是关节角；`qvel` 共 35 个 0；`ctrl` 设成站立角让 PD 初始目标一致。

### 2.6.2 让仿真器加载关键帧

`simulate/src/main.cc` 在模型加载后、物理线程启动前加（已归档为 `资料/main.cc`）：

```cpp
// 加载站立关键帧（第0个keyframe）
if (m->nkey > 0) {
  mj_resetDataKeyframe(m, d, 0);
  mj_forward(m, d);
}
```

重新编译仿真器：

```bash
cd ~/g1_nav_ws/src/unitree_mujoco/simulate/build && make -j4
```

---

## 2.7 结果：姿态锁定了，但机器人仍然倒地

完整测试流程（以后只需两条命令）：

```bash
# 终端 1：启动仿真
source ~/.bashrc
mujoco_sim -r g1 -s scene_23dof.xml

# 终端 2：启动 PD 控制器
source ~/.bashrc
g1_test
```

观察到的现象：

- 机器人**初始姿态正确**，关节被锁在站立角度（关键帧 + PD 都生效了）
- 终端能正常打印 `IMU rpy` 和 `motor[0].q`
- 但一进入仿真，**机器人仍然倒地**，站不住

**结论**：关节角度"锁死"了，但**重心没稳住**。关节 PD 只能把每个关节拉到目标角，不能维持整个身体的平衡——躯干一倾斜、重心投影出支撑面，就会倒。

> 真机之所以能站稳，靠的是"读 IMU → 调关节力矩 → 维持重心"的闭环，真机用的是 MPC/WBC 这类复杂算法。简化版需要加踝关节平衡反馈（见 2.8）。

---

## 2.8 后续尝试：IMU 平衡反馈（写在这里备查）

当前 `test_g1.cpp` 里已经加了踝关节平衡修正，核心逻辑：

```cpp
// 读 IMU 姿态
g_roll  = imu.rpy()[0];
g_pitch = imu.rpy()[1];

// 躯干前倾 → 踝关节往后推
float pitch_adj = std::clamp(-BAL_KP_PITCH * pitch, -BAL_MAX, BAL_MAX);
float roll_adj  = std::clamp(-BAL_KP_ROLL  * roll,  -BAL_MAX, BAL_MAX);
// 踝关节索引 4/10 = ankle_pitch, 5/11 = ankle_roll
if (i == 4 || i == 10) q_target += pitch_adj;
if (i == 5 || i == 11) q_target += roll_adj;
```

参数（`BAL_KP_PITCH=3.0`、`BAL_KP_ROLL=3.0`、`BAL_MAX=0.3`）还需要调，调参顺序：

| 顺序 | 参数 | 起始值 | 调整方向 |
|---|---|---|---|
| 1 | 关节 `KP` | 100 | 站不住 → 加到 200、300 |
| 2 | 关节 `KD` | 5 | 抖动 → 加到 10、15 |
| 3 | `BAL_KP_PITCH` | 3.0 | 前后倒 → 加到 5、8；振荡 → 减到 1 |
| 4 | `BAL_KP_ROLL` | 3.0 | 左右倒 → 加大 |
| 5 | `BAL_MAX` | 0.3 | 修正过猛 → 减到 0.15 |

每次只改一个参数，改完重编译、重启 `g1_test`。

---

## 2.9 本阶段归档文件清单（均在 `资料/` 目录）

| 文件 | 类型 | 说明 |
|---|---|---|
| `collect_stand_q.cpp` | 自己创建 | 连真机采集 29 个站立关节角的脚本 |
| `calc_pelvis_height.py` | 自己创建 | 正向运动学计算 pelvis 高度（得 0.762 m） |
| `test_g1.cpp` | 修改 | G1 站立 PD 控制器：站立角填进 `STAND_Q[]`，`tau` 改 PD，加 IMU 平衡反馈 |
| `main.cc` | 修改 | 仿真器加载站立关键帧（第 0 个 keyframe） |
| `g1_29dof.xml` | 修改 | MJCF 加 `<keyframe name="stand">` |
| `g1_23dof.xml` | 修改 | 去掉 `actuatorfrcrange` 属性 |
| `config.yaml` | 修改 | `enable_elastic_band` 虚拟挂带开关 |
| `cyclonedds_noshm.xml` | 自己创建 | 关闭 CycloneDDS 共享内存，解决窗口闪退（stage1 遗留） |

