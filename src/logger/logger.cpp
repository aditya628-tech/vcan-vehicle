#include "can_socket.hpp"
#include "vehicle.h"
#include <chrono>
#include <iomanip>
#include <iostream>

int main() {
    int s = open_can_socket("vcan0");
    if (s < 0) return 1;

    const auto start = std::chrono::steady_clock::now();
    std::cout << std::fixed << std::setprecision(2);

    while (true) {
        can_frame frame{};
        ssize_t n = read(s, &frame, sizeof(frame));
        if (n < 0) { perror("read"); return 1; }

        double t = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start).count();

        switch (frame.can_id) {
        case VEHICLE_ENGINE_STATUS_FRAME_ID: {
            vehicle_engine_status_t m;
            if (vehicle_engine_status_unpack(&m, frame.data, frame.can_dlc) == 0) {
                std::cout << "[" << t << " s] EngineStatus: "
                          << vehicle_engine_status_engine_speed_decode(m.engine_speed) << " rpm, coolant "
                          << vehicle_engine_status_coolant_temp_decode(m.coolant_temp) << " C\n";
            }
            break;
        }
        case VEHICLE_WHEEL_SPEEDS_FRAME_ID: {
            vehicle_wheel_speeds_t m;
            if (vehicle_wheel_speeds_unpack(&m, frame.data, frame.can_dlc) == 0) {
                std::cout << "[" << t << " s] WheelSpeeds: FL "
                          << vehicle_wheel_speeds_wheel_speed_fl_decode(m.wheel_speed_fl)
                          << "  FR " << vehicle_wheel_speeds_wheel_speed_fr_decode(m.wheel_speed_fr)
                          << "  RL " << vehicle_wheel_speeds_wheel_speed_rl_decode(m.wheel_speed_rl)
                          << "  RR " << vehicle_wheel_speeds_wheel_speed_rr_decode(m.wheel_speed_rr)
                          << " km/h\n";
            }
            break;
        }
        default:
            break;   // ignore messages we don't know
        }
    }
}