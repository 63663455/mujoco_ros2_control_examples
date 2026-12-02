mujoco_ros2_control_examples (Humble + 官方 MuJoCo ros2_control)

基于 mujoco_ros2_control_examples 的 Panda Peg-in-Hole 示例，已将底层仿真接口替换为 ROS 官方维护的 ros-controls/mujoco_ros2_control，在 Ubuntu 22.04 + ROS 2 Humble 下验证通过，MuJoCo 窗口的 GUI 功能（Tab 切换面板、关节坐标系显示等）正常可用。

注意：本仓库使用的是 ros-controls/mujoco_ros2_control（官方维护，ROS 2 Humble 受支持），不是 moveit/mujoco_ros2_control 或第三方分支。仓库中的示例资源（Panda 模型、MoveIt 配置、Peg-in-Hole 控制器）仍来自原 mujoco_ros2_control_examples 仓库。

环境要求
操作系统：Ubuntu 22.04 (Jammy)
ROS 2：Humble
MuJoCo：3.3.7（或其他 3.x 版本，需与 MUJOCO_DIR 一致）
仿真接口：ros-controls/mujoco_ros2_control（官方，Humble 分支 main）
MoveIt 2：ros-humble-moveit

依赖安装

    安装 ROS 2 Humble 与 MoveIt 2
    确保已按官方文档完成 ROS 2 Humble 基础安装，然后安装 MoveIt 2：
    sudo apt update
    sudo apt install -y ros-humble-moveit

    安装系统依赖
    sudo apt install -y libglfw3-dev
    libglfw3-dev 是 MuJoCo 渲染窗口的必需依赖。

    安装官方 mujoco_ros2_control（Humble 二进制包，推荐）
    官方已为 ROS 2 Humble 发布二进制包：
    sudo apt install -y ros-humble-mujoco-ros2-control ros-humble-mujoco-ros2-control-demos
    安装后，ros2_control_node 可执行文件位于 /opt/ros/humble/lib/mujoco_ros2_control/ 下，无需从源码编译底层接口。
    如果希望使用最新特性或自定义 MuJoCo 版本，也可以从源码编译，见文末附录。

*****注意替换下面命令行的“your_path”为你自己的路径********

    下载并配置 MuJoCo
    从 MuJoCo Releases 页面下载 Linux 版本（例如 mujoco-3.3.7-linux-x86_64.tar.gz），解压到固定路径，例如 /home/your_path/work/moveIt2/mujoco/mujoco-3.3.7。
    在 ~/.bashrc 中设置环境变量：
    echo 'export MUJOCO_DIR=/home/your_path/work/moveIt2/mujoco/mujoco-3.3.7' >> ~/.bashrc
    source ~/.bashrc
    MUJOCO_DIR 是编译和运行时定位 MuJoCo 库的关键变量。

编译工作空间

    创建工作空间并获取示例代码
    mkdir -p /home/your_path/work/moveIt2/src
    cd /home/your_path/work/moveIt2/src
    git clone https://github.com/63663455/mujoco_ros2_control_examples.git
    仓库根目录下的内容即为工作空间的 src/ 内容。如果克隆后的目录结构不是直接包含 peg_in_hole/、panda_resources/ 等，请将其中的包目录移到 src/ 下。

    安装 ROS 依赖
    cd /home/your_path/work/moveIt2
    source /opt/ros/humble/setup.bash
    rosdep install --from-paths src --ignore-src -r -y --rosdistro humble

    编译
    cd /home/your_path/work/moveIt2
    source /opt/ros/humble/setup.bash
    export MUJOCO_DIR=/home/your_path/work/moveIt2/mujoco/mujoco-3.3.7 # 根据实际路径调整
    colcon build --symlink-install
    建议全量编译。如果只编译部分包，panda_mujoco 可能被遗漏，导致启动时 $(find panda_mujoco) 失败。
    编译完成后 source 工作空间：
    source /home/your_path/work/moveIt2/install/setup.bash

运行 Peg-in-Hole 示例
cd /home/your_path/work/moveIt2
source /opt/ros/humble/setup.bash
source install/setup.bash
ros2 launch peg_in_hole peg_in_hole.launch.py
启动后应看到 MuJoCo 仿真窗口弹出，Panda 机械臂出现在初始位置。

验证启动是否成功
在另一个终端中：
source /opt/ros/humble/setup.bash
source /home/your_path/work/moveIt2/install/setup.bash
ros2 control list_controllers
ros2 topic hz /clock
ros2 topic echo /joint_states --once
joint_state_broadcaster、panda_arm_controller、panda_hand_controller、admittance_controller、force_torque_broadcaster 都应显示为 active。

MuJoCo 窗口操作
官方 mujoco_ros2_control 支持标准 MuJoCo 快捷键：
Tab：切换左侧 UI 面板
Shift + Tab：切换右侧 UI 面板
F1：显示快捷键参考
J：显示关节轴与旋转方向
F6：循环切换可视化坐标系（Body / Geom / World 等）
鼠标左键拖动：旋转视角
鼠标右键拖动：平移视角
滚轮：缩放
如果 Tab 无响应，先用鼠标点击 MuJoCo 的 3D 仿真画面区域，确保窗口获得键盘焦点。

许可证
本仓库中的示例资源沿用原项目许可证。ros-controls/mujoco_ros2_control 采用 Apache-2.0 许可证。
