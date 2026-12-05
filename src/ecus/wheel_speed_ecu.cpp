#include "can_socket.hpp"
#include "vehicle.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

int main() {
    int s = open_can_socket("vcan0");
    if (s < 0) return 1;

    using clock = std::chrono::steady_clock;
    const auto cycle = std::chrono::milliseconds(50);   // 20 messages per second
    auto next = clock::now();
    const auto start = next;

    while (true) {
        double t = std::chrono::duration<double>(clock::now() - start).count();

        // Vehicle speed varies slowly between 20 and 80 km/h.
        double v = 50.0 + 30.0 * std::sin(t / 10.0);
        // In a turn, the outer wheels spin faster than the inner ones.
        double d = 2.0 * std::sin(t / 4.0);

        vehicle_wheel_speeds_t msg{};
        msg.wheel_speed_fl = vehicle_wheel_speeds_wheel_speed_fl_encode(std::max(0.0, v - d));
        msg.wheel_speed_fr = vehicle_wheel_speeds_wheel_speed_fr_encode(std::max(0.0, v + d));
        msg.wheel_speed_rl = vehicle_wheel_speeds_wheel_speed_rl_encode(std::max(0.0, v - d));
        msg.wheel_speed_rr = vehicle_wheel_speeds_wheel_speed_rr_encode(std::max(0.0, v + d));

        can_frame frame{};
        frame.can_id  = VEHICLE_WHEEL_SPEEDS_FRAME_ID;
        frame.can_dlc = VEHICLE_WHEEL_SPEEDS_LENGTH;
        if (vehicle_wheel_speeds_pack(frame.data, &msg, sizeof(frame.data)) < 0) {
            std::cerr << "pack failed\n";
            return 1;
        }

        if (write(s, &frame, sizeof(frame)) != sizeof(frame)) {
            perror("write");
            return 1;
        }

        next += cycle;
        std::this_thread::sleep_until(next);
    }
}