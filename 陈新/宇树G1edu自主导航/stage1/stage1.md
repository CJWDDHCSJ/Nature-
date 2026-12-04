# 环境要求（ubuntu22.04）： 

   - ROS2 Humble（官方一键脚本）
   - colcon 编译工具、rosdep
   - Nav2 包：`ros-humble-nav2-bringup`、rviz2（可视化工具，看机器人、雷达点云、地图、规划路径）
   - Livox 驱动、livox_ros_driver2（仿真、真机都要用 MID360 雷达）

   - MuJoCo 2.3.x（推荐稳定版，不要最新 beta）
   - 安装`mujoco-py`或者官方新的`mujoco`python binding
   - 宇树 G1 EDU ROS2 包（Unitree 官方 G1-ROS2 仓库，里面自带 G1 的 MuJoCo xml 模型！直接下载，不用自己建模）

## 0.1 安装 ROS2 Humble（官方一键脚本）
**设置源、依赖、一键安装**

> sudo apt update && sudo apt install curl gnupg lsb-release

> sudo curl -sSL https://raw.githubusercontent.com/ros/rosdistro/master/ros.key -o /usr/share/keyrings/ros-archive-keyring.gpg

> echo "deb [arch=$(dpkg --print-architecture) signed-by=/usr/share/keyrings/ros-archive-keyring.gpg] http://packages.ros.org/ros2/ubuntu $(source /etc/os-release && echo $UBUNTU_CODENAME) main" | sudo tee /etc/apt/sources.list.d/ros2.list > /dev/null

> sudo apt update

> sudo apt install ros-humble-desktop-full

**配置自动 source（新开终端自动加载 ROS2）**

> echo "source /opt/ros/humble/setup.bash" >> ~/.bashrc

> source ~/.bashrc

**验证 ROS2**
> echo $ROS_DISTRO

输出应该包含 `humble`，代表成功。

## 0.2 安装编译工具 rosdep、colcon

> sudo apt install python3-colcon-common-extensions 

> python3-rosdep python3-rosinstall 

> python3-rosinstall-generator python3-wstool 

> build-essential

> echo 'export ROSDISTRO_INDEX_URL=https://mirrors.tuna.tsinghua.edu.cn/rosdistro/index-v4.yaml' >> ~/.bashrc

> source ~/.bashrc

## 0.3 安装 Nav2 + rviz2

> sudo apt install ros-humble-nav2-bringup 

> ros-humble-nav2-rviz-plugins

**验证 rviz2**

> rviz2

## 0.4 安装 Livox 驱动 livox_ros_driver2（MID360 雷达，仿真和真机共用同一套话题）


> cd ~

> mkdir -p g1_nav_ws/src

> cd ~/g1_nav_ws/src

> git clone https://github.com/Livox-SDK/livox_ros_driver2.git

> cd livox_ros_driver2

**安装 Livox-SDK2**

> cd ~

> git clone https://github.com/Livox-SDK/Livox-SDK2.git

> cd Livox-SDK2

> mkdir build && cd build

> cmake ..

> make -j$(nproc)

> sudo make install

> sudo ldconfig

**安装完成验证：**

> ls /usr/local/lib/liblivox_lidar_sdk_shared.so

**构建 livox 驱动（livox 需要 cmake 编译）**

> cd ~/g1_nav_ws/src/livox_ros_driver2

> ./build.sh humble

**回到工作空间根目录编译**

> cd ~/g1_nav_ws

> colcon build --packages-select livox_ros_driver2

> source install/setup.bash

## 0.5 安装 MuJoCo 2.3.7

> cd ~

> sudo apt install python3-pip

> pip install mujoco==2.3.7

> pip install mediapy

**版本过底(不能适配mujoco可视化窗口)，升级**
> pip3 install --force-reinstall mujoco==3.3.6

**验证 MuJoCo**
> python3 -c "import mujoco; print(mujoco.__version__)"

**额外依赖（图形渲染，否则 mujoco 窗口黑屏）**
> sudo apt install libgl1-mesa-glx libglew-dev libosmesa6-dev