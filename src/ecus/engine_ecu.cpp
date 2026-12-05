#include "can_socket.hpp"
#include "vehicle.h"
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

int main() {
    int s = open_can_socket("vcan0");
    if (s < 0) return 1;

    using clock = std::chrono::steady_clock;
    const auto cycle = std::chrono::milliseconds(100);
    auto next = clock::now();
    const auto start = next;

    while (true) {
        double t = std::chrono::duration<double>(clock::now() - start).count();

        // Physical values (what a real ECU would measure)
        double rpm    = 1900.0 + 1100.0 * std::sin(t / 3.0);
        double temp_c = 90.0 - 70.0 * std::exp(-t / 60.0);

        // Convert to raw signal values using the DBC-generated functions
        vehicle_engine_status_t msg{};
        msg.engine_speed = vehicle_engine_status_engine_speed_encode(rpm);
        msg.coolant_temp = vehicle_engine_status_coolant_temp_encode(temp_c);

        can_frame frame{};
        frame.can_id  = VEHICLE_ENGINE_STATUS_FRAME_ID;
        frame.can_dlc = VEHICLE_ENGINE_STATUS_LENGTH;
        if (vehicle_engine_status_pack(frame.data, &msg, sizeof(frame.data)) < 0) {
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