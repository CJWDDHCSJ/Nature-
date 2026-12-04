// G1 站立 PD 控制器
// 订阅 rt/lowstate 打印机器人姿态，发布 rt/lowcmd 用 PD 控制让机器人站立
// 站立目标角来自真机站立姿态采集（domain 0, enp2s0）
// 使用 unitree_hg IDL（G1 的底层协议）
// 注意：unitree_mujoco 仿真器不校验 CRC，所以 crc 设为 0 即可

#include <unitree/robot/channel/channel_publisher.hpp>
#include <unitree/robot/channel/channel_subscriber.hpp>
#include <unitree/idl/hg/LowCmd_.hpp>
#include <unitree/idl/hg/LowState_.hpp>

#include <cstdint>
#include <iostream>
#include <thread>
#include <chrono>
#include <atomic>
#include <algorithm>


using namespace unitree::robot;

const std::string TOPIC_LOWCMD = "rt/lowcmd";
const std::string TOPIC_LOWSTATE = "rt/lowstate";
constexpr int G1_MOTOR_NUM = 29;

// 站立目标角：从真机站立姿态采集（rt/lowstate 的 motor_state[i].q）
// 顺序：0-5 左腿, 6-11 右腿, 12-14 腰, 15-21 左臂, 22-28 右臂
const float STAND_Q[G1_MOTOR_NUM] = {
  -0.289837, -0.001602,  0.000964,  0.639346, -0.394338,  0.013112,
  -0.300294,  0.011053, -0.012562,  0.652070, -0.365800, -0.011245,
   0.000911,  0.000091, -0.000309,
   0.286974,  0.130029, -0.005848,  0.980729,  0.056913,  0.016706,  0.025658,
   0.293518, -0.134056,  0.017497,  0.981724, -0.121220, -0.003392, -0.039943
};

// PD 参数（可调）
constexpr float KP = 100.0f;
constexpr float KD = 5.0f;
// IMU 躯干姿态（供平衡控制使用）
std::atomic<float> g_roll{0.0f}, g_pitch{0.0f};

// 平衡控制增益（可调）
constexpr float BAL_KP_PITCH = 3.0f;   // 前后平衡增益
constexpr float BAL_KP_ROLL  = 3.0f;   // 左右平衡增益
constexpr float BAL_MAX      = 0.3f;   // 修正量上限，防止过猛


void LowStateHandler(const void *message) {
  auto *state = reinterpret_cast<const unitree_hg::msg::dds_::LowState_ *>(message);
  const auto &imu = state->imu_state();

  g_roll  = imu.rpy()[0];   // 左右倾
  g_pitch = imu.rpy()[1];   // 前后倾

  std::cout << "IMU rpy: "
            << imu.rpy()[0] << ", " << imu.rpy()[1] << ", " << imu.rpy()[2]
            << "   motor[0].q=" << state->motor_state()[0].q()
            << "  motor[0].dq=" << state->motor_state()[0].dq()
            << std::endl;
}

int main(int argc, char **argv) {
  // domain 1 与仿真器一致；网卡用 lo
  ChannelFactory::Instance()->Init(1, "lo");

  ChannelSubscriberPtr<unitree_hg::msg::dds_::LowState_> state_sub(
      new ChannelSubscriber<unitree_hg::msg::dds_::LowState_>(TOPIC_LOWSTATE));
  state_sub->InitChannel(LowStateHandler, 1);

  ChannelPublisherPtr<unitree_hg::msg::dds_::LowCmd_> cmd_pub(
      new ChannelPublisher<unitree_hg::msg::dds_::LowCmd_>(TOPIC_LOWCMD));
  cmd_pub->InitChannel();

  unitree_hg::msg::dds_::LowCmd_ cmd;
  cmd.mode_pr(0);
  cmd.mode_machine(0);
  for (int i = 0; i < G1_MOTOR_NUM; ++i) {
    cmd.motor_cmd()[i].mode(0x01);       // PMSM servo mode
    cmd.motor_cmd()[i].q(STAND_Q[i]);    // 站立目标角
    cmd.motor_cmd()[i].dq(0.0);          // 目标角速度 0
    cmd.motor_cmd()[i].kp(KP);           // 位置刚度
    cmd.motor_cmd()[i].kd(KD);           // 阻尼
    cmd.motor_cmd()[i].tau(0.0);         // 无前馈力矩
  }
  cmd.crc(0);   // 仿真器不校验 CRC

  std::cout << "G1 PD stand: kp=" << KP << " kd=" << KD
            << ", publishing to " << G1_MOTOR_NUM
            << " motors on " << TOPIC_LOWCMD << " (domain 1, lo)" << std::endl;
            
  while (true) {
    // 读取当前躯干姿态
    float pitch = g_pitch.load();
    float roll  = g_roll.load();

    // 平衡修正：躯干前倾 → 踝关节往后推
    float pitch_adj = std::clamp(-BAL_KP_PITCH * pitch, -BAL_MAX, BAL_MAX);
    float roll_adj  = std::clamp(-BAL_KP_ROLL  * roll,  -BAL_MAX, BAL_MAX);

    // 踝关节索引：4/10 = ankle_pitch, 5/11 = ankle_roll
    for (int i = 0; i < G1_MOTOR_NUM; ++i) {
      float q_target = STAND_Q[i];
      if (i == 4 || i == 10) q_target += pitch_adj;
      if (i == 5 || i == 11) q_target += roll_adj;
      cmd.motor_cmd()[i].q(q_target);
    }

    cmd_pub->Write(cmd);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }

  return 0;
}
