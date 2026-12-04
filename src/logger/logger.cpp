#include "can_socket.hpp"
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>

int main() {
    int s = open_can_socket("vcan0");
    if (s < 0) return 1;

    const auto start = std::chrono::steady_clock::now();
    std::cout << std::fixed << std::setprecision(3);

    while (true) {
        can_frame frame{};
        ssize_t n = read(s, &frame, sizeof(frame));   // waits for the next message
        if (n < 0) { perror("read"); return 1; }

        double t = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start).count();

        if (frame.can_id == 0x100 && frame.can_dlc >= 3) {
            uint16_t rpm = static_cast<uint16_t>(frame.data[0] | (frame.data[1] << 8));
            int temp_c   = static_cast<int>(frame.data[2]) - 40;
            std::cout << "[" << t << " s] EngineStatus: "
                      << rpm << " rpm, coolant " << temp_c << " C\n";
        }
    }
}