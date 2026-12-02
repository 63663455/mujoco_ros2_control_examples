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

    下载并配置 MuJoCo
    从 MuJoCo Releases 页面下载 Linux 版本（例如 mujoco-3.3.7-linux-x86_64.tar.gz），解压到固定路径，例如 /home/tp/work/moveIt2/mujoco/mujoco-3.3.7。
    在 ~/.bashrc 中设置环境变量：
    echo 'export MUJOCO_DIR=/home/tp/work/moveIt2/mujoco/mujoco-3.3.7' >> ~/.bashrc
    source ~/.bashrc
    MUJOCO_DIR 是编译和运行时定位 MuJoCo 库的关键变量。

编译工作空间

    创建工作空间并获取示例代码
    mkdir -p /home/tp/work/moveIt2/src
    cd /home/tp/work/moveIt2/src
    git clone https://github.com/63663455/mujoco_ros2_control_examples.git
    仓库根目录下的内容即为工作空间的 src/ 内容。如果克隆后的目录结构不是直接包含 peg_in_hole/、panda_resources/ 等，请将其中的包目录移到 src/ 下。

    安装 ROS 依赖
    cd /home/tp/work/moveIt2
    source /opt/ros/humble/setup.bash
    rosdep install --from-paths src --ignore-src -r -y --rosdistro humble

    编译
    cd /home/tp/work/moveIt2
    source /opt/ros/humble/setup.bash
    export MUJOCO_DIR=/home/tp/work/moveIt2/mujoco/mujoco-3.3.7 # 根据实际路径调整
    colcon build --symlink-install
    建议全量编译。如果只编译部分包，panda_mujoco 可能被遗漏，导致启动时 $(find panda_mujoco) 失败。
    编译完成后 source 工作空间：
    source /home/tp/work/moveIt2/install/setup.bash

运行 Peg-in-Hole 示例
cd /home/tp/work/moveIt2
source /opt/ros/humble/setup.bash
source install/setup.bash
ros2 launch peg_in_hole peg_in_hole.launch.py
启动后应看到 MuJoCo 仿真窗口弹出，Panda 机械臂出现在初始位置。

验证启动是否成功
在另一个终端中：
source /opt/ros/humble/setup.bash
source /home/tp/work/moveIt2/install/setup.bash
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

关键配置说明

    硬件接口插件
    URDF 的 <ros2_control> 标签中，必须使用官方插件名 mujoco_ros2_control/MujocoSystemInterface，并通过 <param name="mujoco_model"> 指定 MJCF 场景文件：
    <hardware> <plugin>mujoco_ros2_control/MujocoSystemInterface</plugin> <param name="mujoco_model">$(find panda_mujoco)/franka_emika_panda/scene.xml</param>

</hardware>

    仿真节点
    必须使用 mujoco_ros2_control 包自带的 ros2_control_node，而不是 controller_manager 的通用节点：
    ros2_control_node = Node(
    package="mujoco_ros2_control",
    executable="ros2_control_node",
    output="both",
    parameters=[
    moveit_config.robot_description,
    ros2_controllers_path,
    {"use_sim_time": True},
    ],
    )

    单一硬件接口（重要）
    Peg-in-Hole 示例中，机械臂和夹爪的关节应合并在同一个 <ros2_control> 标签内，只保留一个 MujocoSystemInterface 实例。这样 MuJoCo 只启动一个仿真循环和一个时钟源，避免 Detected jump back in time 的 TF 时间戳冲突。
    如果拆成两个 <ros2_control> 标签（PandaFakeSystem + PandaHandFakeSystem），每个实例会独立加载 scene.xml 并各自发布 /clock，容易导致时间戳交错和 TF 缓冲区反复清空。

    FT 传感器
    官方 mujoco_ros2_control 要求 URDF 中 <sensor> 标签必须包含 mujoco_type 参数，FTS 对应 "fts"，并通过 mujoco_sensor_name 指向 MJCF 中的传感器基础名：
    <sensor name="ft_sensor"> <param name="mujoco_type">fts</param> <param name="mujoco_sensor_name">ft_sensor</param> <state_interface name="force.x"/> <state_interface name="force.y"/> <state_interface name="force.z"/> <state_interface name="torque.x"/> <state_interface name="torque.y"/> <state_interface name="torque.z"/>

</sensor> MJCF 中需要对应定义 <force name="ft_sensor_force" .../> 和 <torque name="ft_sensor_torque" .../>。

常见问题

Detected jump back in time 反复出现
通常是多个 MujocoSystemInterface 实例各自发布 /clock 导致的。将机械臂和夹爪的 <ros2_control> 合并为一个，只保留一个硬件接口，即可消除。

admittance_controller 报 Joint panda_jointN not found in urdf_joint_data_
admittance_controller 的运动学插件依赖 robot_description 参数。如果该参数没有正确传递到控制器命名空间，运动学插件就无法解析关节。检查 ros2_control_node 的 parameters 中是否包含了 moveit_config.robot_description，并确认控制器的 robot_description 参数可读：
ros2 param get /admittance_controller robot_description

Tab 或 F1 无响应
先用鼠标点击 MuJoCo 的 3D 画面区域，确保窗口获得键盘焦点。官方版本对快捷键的支持是完整的，无响应通常是焦点问题。

MuJoCo failed to load the model
用 MuJoCo 原生 simulate 工具单独打开 scene.xml，排除模型文件本身的 XML 语法问题：
$MUJOCO_DIR/bin/simulate /path/to/scene.xml

许可证
本仓库中的示例资源沿用原项目许可证。ros-controls/mujoco_ros2_control 采用 Apache-2.0 许可证。
