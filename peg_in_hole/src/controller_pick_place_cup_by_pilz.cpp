#include <rclcpp/rclcpp.hpp>
#include <moveit/move_group_interface/move_group_interface.h>
#include <moveit/planning_scene_interface/planning_scene_interface.h>
#include <geometry_msgs/msg/wrench_stamped.hpp>
#include <control_msgs/action/gripper_command.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <vector>
#include <string>
#include <memory>

class PickPlacePilzNode : public rclcpp::Node {
public:
    using GripperCommand = control_msgs::action::GripperCommand;
    using MoveGroup = moveit::planning_interface::MoveGroupInterface;

    // 一个搬运点：x、y 为该点在 panda_link0 下的平面位置，cup_center_z 为该点杯子中心的 Z 高度
    struct Waypoint {
        double x;
        double y;
        double cup_center_z;
    };

    PickPlacePilzNode() : Node("pick_place_pilz_node") {
        trigger_srv_ = this->create_service<std_srvs::srv::Trigger>(
            "start_pick_place",
            std::bind(&PickPlacePilzNode::executeSequence, this,
                      std::placeholders::_1, std::placeholders::_2));

        ft_sub_ = this->create_subscription<geometry_msgs::msg::WrenchStamped>(
            "/force_torque_broadcaster/wrench", 10,
            [this](const geometry_msgs::msg::WrenchStamped::SharedPtr msg) {
                current_force_z_ = msg->wrench.force.z;
            });

        gripper_client_ = rclcpp_action::create_client<GripperCommand>(
            this, "/panda_hand_controller/gripper_cmd");

        RCLCPP_INFO(this->get_logger(),
                    "Pick & Place (Pilz) 多段节点已启动，等待 /start_pick_place ...");
    }

private:
    // ================== 常量 ==================
    static constexpr double APPROACH_Z = 0.450;       // 安全高度（起点/终点上方）
    static constexpr double GRASP_Z_OFFSET = 0.025;   // 抓取时在 cup_center_z 上再下降的余量
    static constexpr double GRIPPER_OPEN_CMD = 255.0;
    static constexpr double GRIPPER_CLOSE_CMD = 100.0;

    // ================== 工具：规划并执行 ==================
    bool planAndExecute(const std::shared_ptr<MoveGroup>& arm,
                        const std::string& planner_id,
                        const geometry_msgs::msg::PoseStamped& target,
                        double vel_scale, double acc_scale) {
        arm->setPlannerId(planner_id);
        arm->setMaxVelocityScalingFactor(vel_scale);
        arm->setMaxAccelerationScalingFactor(acc_scale);
        arm->setPoseTarget(target);

        MoveGroup::Plan plan;
        if (arm->plan(plan) != moveit::core::MoveItErrorCode::SUCCESS) {
            RCLCPP_ERROR(this->get_logger(),
                         "规划失败: planner=%s, target=(%.3f, %.3f, %.3f)",
                         planner_id.c_str(),
                         target.pose.position.x,
                         target.pose.position.y,
                         target.pose.position.z);
            return false;
        }
        arm->execute(plan);
        return true;
    }

    // ================== 工具：夹爪控制 ==================
    void controlGripper(double position, double max_effort) {
        if (!gripper_client_->wait_for_action_server(std::chrono::seconds(2))) {
            RCLCPP_WARN(this->get_logger(), "夹爪 Action 服务器未就绪！");
            return;
        }
        auto goal = GripperCommand::Goal();
        goal.command.position = position;
        goal.command.max_effort = max_effort;
        gripper_client_->async_send_goal(goal);
    }

    // ================== 核心：一段 Pick & Place ==================
    bool pickAndPlace(const std::shared_ptr<MoveGroup>& arm,
                      moveit::planning_interface::PlanningSceneInterface& psi,
                      const Waypoint& from,
                      const Waypoint& to) {
        RCLCPP_INFO(this->get_logger(),
                    "=== 开始搬运: 起点(%.3f, %.3f) -> 终点(%.3f, %.3f) ===",
                    from.x, from.y, to.x, to.y);

        // 统一姿态：夹爪朝下（绕 X 轴 180°），保证杯子竖直
        geometry_msgs::msg::PoseStamped target;
        target.header.frame_id = "panda_link0";
        target.pose.orientation.x = 1.0;
        target.pose.orientation.y = 0.0;
        target.pose.orientation.z = 0.0;
        target.pose.orientation.w = 0.0;

        // STEP 1: 完全打开夹爪
        controlGripper(GRIPPER_OPEN_CMD, 40.0);
        rclcpp::sleep_for(std::chrono::milliseconds(1200));

        // STEP 2: PTP 到起点上方（安全高度）
        target.pose.position.x = from.x;
        target.pose.position.y = from.y;
        target.pose.position.z = APPROACH_Z;
        if (!planAndExecute(arm, "PTP", target, 0.4, 0.4)) return false;

        // STEP 3: LIN 下降到抓取高度
        target.pose.position.z = from.cup_center_z + GRASP_Z_OFFSET;
        if (!planAndExecute(arm, "LIN", target, 0.4, 0.4)) {
            RCLCPP_WARN(this->get_logger(), "LIN 下降失败，降级 PTP");
            if (!planAndExecute(arm, "PTP", target, 0.4, 0.4)) return false;
        }

        // STEP 4: 闭合夹爪
        controlGripper(GRIPPER_CLOSE_CMD, 100.0);
        rclcpp::sleep_for(std::chrono::milliseconds(1500));
        RCLCPP_INFO(this->get_logger(), "感应力 Z: %.3f N", std::abs(current_force_z_));

        // STEP 5: Attach 杯子到 panda_hand
        moveit_msgs::msg::AttachedCollisionObject attached;
        attached.link_name = "panda_hand";
        attached.object.id = "cup_body";
        attached.object.header.frame_id = "panda_hand";
        attached.touch_links = {"panda_leftfinger", "panda_rightfinger", "panda_hand"};
        attached.object.operation = moveit_msgs::msg::CollisionObject::ADD;
        psi.applyAttachedCollisionObject(attached);

        // STEP 6: 缓慢提升到安全高度（降低速度防止滑落）
        target.pose.position.z = APPROACH_Z;
        if (!planAndExecute(arm, "LIN", target, 0.2, 0.2)) {
            RCLCPP_WARN(this->get_logger(), "提升 LIN 失败，降级 PTP");
            if (!planAndExecute(arm, "PTP", target, 0.2, 0.2)) return false;
        }

        // STEP 7: PTP 跨空间到终点上方
        target.pose.position.x = to.x;
        target.pose.position.y = to.y;
        target.pose.position.z = APPROACH_Z;
        if (!planAndExecute(arm, "PTP", target, 0.3, 0.3)) return false;

        // STEP 8: LIN 下降到放置高度
        target.pose.position.z = to.cup_center_z + 0.05;
        if (!planAndExecute(arm, "LIN", target, 0.4, 0.4)) {
            RCLCPP_WARN(this->get_logger(), "LIN 放置下降失败，降级 PTP");
            if (!planAndExecute(arm, "PTP", target, 0.4, 0.4)) return false;
        }

        // STEP 9: 打开夹爪并 Detach
        controlGripper(GRIPPER_OPEN_CMD, 40.0);
        rclcpp::sleep_for(std::chrono::milliseconds(1200));
        attached.object.operation = moveit_msgs::msg::CollisionObject::REMOVE;
        psi.applyAttachedCollisionObject(attached);

        // STEP 10: 撤离到安全高度
        target.pose.position.z = APPROACH_Z;
        if (!planAndExecute(arm, "LIN", target, 0.4, 0.4)) {
            RCLCPP_WARN(this->get_logger(), "LIN 撤离到安全高度,降级  PTP");
            if (!planAndExecute(arm, "PTP", target, 0.4, 0.4)) return false;
        } 

        RCLCPP_INFO(this->get_logger(), "=== 搬运完成 ===");
        return true;
    }

    // ================== 服务入口：A -> B -> C -> D ==================
    void executeSequence(const std::shared_ptr<std_srvs::srv::Trigger::Request>,
                         std::shared_ptr<std_srvs::srv::Trigger::Response> response) {
        auto arm = std::make_shared<MoveGroup>(shared_from_this(), "panda_arm");
        moveit::planning_interface::PlanningSceneInterface psi;

        // Pilz 流水线在整段流程中固定，每段内部只切换 PTP/LIN 算法
        arm->setPlanningPipelineId("pilz_industrial_motion_planner");

        // 搬运路线：A -> B -> C -> D
        // 注意：cup_center_z 是“该点杯子中心的高度”，请按你实际场景调整
        std::vector<Waypoint> route = {
            {0.5,  0.0,  0.247},   // A：红色孔块顶面
            {0.4,  0.2,  0.25},    // B：蓝色地板
            {0.4, -0.2,  0.25},    // C
            {0.5, -0.2,  0.25},    // D
            {0.5, 0.2,  0.25},    // D
        };

        for (size_t i = 0; i + 1 < route.size(); ++i) {
            if (!pickAndPlace(arm, psi, route[i], route[i + 1])) {
                response->success = false;
                response->message = "第 " + std::to_string(i + 1) + " 段搬运失败 (A->B 为第 1 段)";
                return;
            }
        }

        response->success = true;
        response->message = "多段 Pick and Place 全部完成 (A->B->C->D)";
    }

    // ================== 成员 ==================
    rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr trigger_srv_;
    rclcpp::Subscription<geometry_msgs::msg::WrenchStamped>::SharedPtr ft_sub_;
    rclcpp_action::Client<GripperCommand>::SharedPtr gripper_client_;
    double current_force_z_ = 0.0;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<PickPlacePilzNode>();
    rclcpp::executors::MultiThreadedExecutor executor;
    executor.add_node(node);
    executor.spin();
    rclcpp::shutdown();
    return 0;
}