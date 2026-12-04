#include <unitree/robot/channel/channel_subscriber.hpp>
#include <unitree/idl/hg/LowState_.hpp>
#include <iostream>
#include <iomanip>
#include <unistd.h>

using namespace unitree::robot;

const int MOTOR_NUM = 29;

void LowStateHandler(const void *message) {
  auto *state = reinterpret_cast<const unitree_hg::msg::dds_::LowState_ *>(message);
  static int frame = 0;
  if (++frame % 50 == 0) {          // 每 50 帧打印一次，避免刷屏
    std::cout << std::fixed << std::setprecision(6);
    for (int i = 0; i < MOTOR_NUM; ++i) {
      std::cout << state->motor_state()[i].q() << " ";
    }
    std::cout << std::endl;
  }
}

int main(int argc, char **argv) {
  std::string iface = (argc > 1) ? argv[1] : "enp2s0";
  ChannelFactory::Instance()->Init(0, iface);   // domain 0，有线网卡

  ChannelSubscriber<unitree_hg::msg::dds_::LowState_> sub("rt/lowstate");
  sub.InitChannel(LowStateHandler, 1);

  std::cout << "Collecting from rt/lowstate on " << iface
            << " (domain 0). Press Ctrl+C to stop." << std::endl;
  while (true) sleep(1);
  return 0;
}
