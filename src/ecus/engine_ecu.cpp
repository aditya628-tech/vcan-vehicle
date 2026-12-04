#include "can_socket.hpp"
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <thread>

int main() {
    int s = open_can_socket("vcan0");
    if (s < 0) return 1;

    using clock = std::chrono::steady_clock;
    const auto cycle = std::chrono::milliseconds(100);   // send every 100 ms
    auto next = clock::now();
    const auto start = next;

    while (true) {
        double t = std::chrono::duration<double>(clock::now() - start).count();

        // Fake but plausible behaviour: rpm swings between 800 and 3000,
        // coolant warms up from 20 °C towards 90 °C.
        uint16_t rpm  = static_cast<uint16_t>(1900.0 + 1100.0 * std::sin(t / 3.0));
        double temp_c = 90.0 - 70.0 * std::exp(-t / 60.0);
        uint8_t temp_raw = static_cast<uint8_t>(temp_c + 40.0);

        can_frame frame{};
        frame.can_id  = 0x100;
        frame.can_dlc = 3;
        frame.data[0] = rpm & 0xFF;          // low byte first
        frame.data[1] = (rpm >> 8) & 0xFF;   // then high byte
        frame.data[2] = temp_raw;

        if (write(s, &frame, sizeof(frame)) != sizeof(frame)) {
            perror("write");
            return 1;
        }

        next += cycle;                        // keep a fixed 100 ms rhythm
        std::this_thread::sleep_until(next);
    }
}