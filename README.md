# vcan-vehicle

A small virtual vehicle network that runs entirely on a Raspberry Pi 5. Simulated ECUs written in C++ exchange CAN messages over Linux's virtual CAN interface (`vcan0`), and a logger receives and decodes them. All messages are defined once in a DBC file, and the C++ encoding/decoding code is generated from it.

No extra hardware is needed. If a CAN board is added later, the same programs can be pointed at a real bus by changing the interface name from `vcan0` to `can0`.

## Milestones

| # | Milestone | State |
|---|---|---|
| 1 | Engine ECU and logger, signals packed by hand | Done |
| 2 | Wheel-speed ECU and a shared DBC file with generated C code | Done |
| 3 | Log to file, detect missing messages and out-of-range values | Planned |
| 4 | Live web dashboard served from the Pi | Planned |
| 5 | Docker container, so the project can be developed on an Ubuntu laptop | Planned |

### Milestone 1: Engine ECU and logger (done)

- Set up a virtual CAN bus (`vcan0`) with `can-utils` and tested it with `candump`, `cansend` and `cangen`.
- Wrote a shared helper (`can_socket.hpp`) that opens a raw CAN socket on a given interface.
- Wrote `engine_ecu`, which sends the **EngineStatus** message every 100 ms with a simulated engine speed and coolant temperature.
- Wrote `logger`, which receives frames, decodes them and prints each value with a timestamp.
- Packed and unpacked the signals by hand (byte shifting and the +40 temperature offset).
- Used `sleep_until` with a fixed deadline so the send cycle does not drift.

### Milestone 2: Wheel-speed ECU and DBC file (done)

- Wrote `dbc/vehicle.dbc`, which defines both messages and their signals (bit position, length, factor, offset, range, unit) and their cycle times.
- Added a script (`scripts/gen_dbc_code.sh`) that uses `cantools` to generate C code (`src/generated/vehicle.h` and `vehicle.c`) from the DBC file.
- Added a second ECU, `wheel_speed_ecu`, which sends the **WheelSpeeds** message every 50 ms.
- Replaced the hand-written packing in `engine_ecu` and `logger` with the generated pack/unpack and encode/decode functions, so sender and receiver can no longer disagree about the message format.
- Extended `logger` to route incoming frames by ID and decode both messages.
- Moved the build to a CMake setup with a helper function, so adding an ECU takes two lines.
- Cross-check option: `candump vcan0 | cantools decode dbc/vehicle.dbc` decodes the traffic using only the DBC file, independent of the C++ code.

### Milestone 3: Logging and fault detection (planned)

- Save decoded values to a log file with timestamps.
- Detect a message that stops arriving (for example, by stopping one ECU).
- Detect signal values outside the ranges defined in the DBC file.

### Milestone 4: Web dashboard (planned)

- Serve a simple web page from the Pi that shows live values and a short history graph.

### Milestone 5: Docker container (planned)

- Package the toolchain (compiler, CMake, `can-utils`, `cantools`) in a Docker image.
- Run it with the host network so it can use the host's `vcan0`.
- Goal: work on the same project in Ubuntu on a laptop.

## How it works

```
 engine_ecu          wheel_speed_ecu         Linux kernel            logger
 (every 100 ms)      (every 50 ms)           (vcan0 virtual bus)     (receiver)
      │                    │                       │                    │
      │── EngineStatus ───►│                       │                    │
      │   (ID 0x100)       │── WheelSpeeds ───────►│                    │
      │──────────────────────── write(frame) ─────►│                    │
      │                                            │── copy delivered ─►│
      │                                            │                    │ route by ID
      │                                            │                    │ unpack with generated code
      │                                            │                    │ print with timestamp
```

The programs never talk to each other directly. Each talks only to `vcan0`, and the kernel delivers every frame to all listeners, the same way real ECUs share a wire.

## Messages

Both messages are defined in `dbc/vehicle.dbc`. The C++ code uses functions generated from that file.

**EngineStatus**, ID `0x100`, 3 bytes, every 100 ms, sent by EngineECU.

| Bits | Signal | Encoding |
|---|---|---|
| 0-15 | EngineSpeed (rpm) | 16-bit unsigned, little-endian, factor 1 |
| 16-23 | CoolantTemp (degC) | 8-bit unsigned, factor 1, offset -40 |

**WheelSpeeds**, ID `0x200`, 8 bytes, every 50 ms, sent by WheelSpeedECU.

| Bits | Signal | Encoding |
|---|---|---|
| 0-15 | WheelSpeedFL (km/h) | 16-bit unsigned, little-endian, factor 0.01 |
| 16-31 | WheelSpeedFR (km/h) | same |
| 32-47 | WheelSpeedRL (km/h) | same |
| 48-63 | WheelSpeedRR (km/h) | same |

Physical value = raw value x factor + offset. Examples: a stored coolant byte of 130 means 90 degC, and a raw wheel value of 5000 means 50.00 km/h.

## Requirements

- Raspberry Pi 5 running Raspberry Pi OS, reachable over SSH
- `build-essential`, `cmake`, `can-utils`, `python3-venv`
- `cantools` (Python), installed in a virtual environment inside the project

```bash
sudo apt update
sudo apt install -y build-essential cmake can-utils python3-venv

python3 -m venv .venv
source .venv/bin/activate
pip install cantools
```

## Project structure

```
vcan-vehicle/
├── CMakeLists.txt
├── README.md
├── .gitignore
├── dbc/
│   └── vehicle.dbc              # message and signal definitions (single source of truth)
├── scripts/
│   ├── setup_vcan.sh            # brings up vcan0 (rerun after every reboot)
│   └── gen_dbc_code.sh          # generates C code from the DBC file
├── src/
│   ├── common/
│   │   └── can_socket.hpp       # shared helper: opens a CAN socket
│   ├── generated/               # generated from dbc/vehicle.dbc (do not edit by hand)
│   │   ├── vehicle.h
│   │   └── vehicle.c
│   ├── ecus/
│   │   ├── engine_ecu.cpp       # simulated engine ECU
│   │   └── wheel_speed_ecu.cpp  # simulated wheel-speed ECU
│   └── logger/
│       └── logger.cpp           # receives and decodes messages
├── dashboard/                   # planned: web dashboard
├── tests/                       # planned
├── logs/                        # recorded CAN logs (not committed)
├── docs/
├── .venv/                       # Python environment (not committed)
└── build/                       # generated by CMake (not committed)
```

## Build

Generate the C code from the DBC file (rerun this whenever `dbc/vehicle.dbc` changes), then build:

```bash
./scripts/gen_dbc_code.sh
cmake -S . -B build
cmake --build build
```

## Run

The virtual interface disappears on reboot, so create it first:

```bash
./scripts/setup_vcan.sh
```

Then use separate terminals (for example, separate SSH sessions):

```bash
./build/logger            # terminal 1: listens and prints decoded values
./build/engine_ecu        # terminal 2: sends EngineStatus every 100 ms
./build/wheel_speed_ecu   # terminal 3: sends WheelSpeeds every 50 ms
```

Expected logger output (values will differ). Engine lines appear about every 0.1 s and wheel-speed lines about every 0.05 s, interleaved:

```
[12.30 s] EngineStatus: 2410.00 rpm, coolant 31.00 C
[12.35 s] WheelSpeeds: FL 48.20  FR 51.80  RL 48.20  RR 51.80 km/h
```

Optional independent check, decoding the raw traffic with only the DBC file:

```bash
source .venv/bin/activate
candump vcan0 | cantools decode dbc/vehicle.dbc
```

## Useful commands

```bash
cantools dump dbc/vehicle.dbc    # print all messages and signals in the DBC file
ip link show vcan0               # check that the interface is up
cansend vcan0 123#DEADBEEF       # send a single test frame
cangen vcan0                     # send random traffic
candump -l vcan0                 # record traffic to a log file
```

## Notes

- Each ECU schedules its sends against a fixed next deadline (`sleep_until`) rather than sleeping a fixed time, so its cycle does not drift. The two ECUs run at different rates, as real ECUs do.
- The DBC file is the single source of truth for the message format. Do not edit the files in `src/generated/`; change the DBC file and rerun `./scripts/gen_dbc_code.sh`.
- The Pi 5 handles GPIO through the RP1 chip, so the older `RPi.GPIO` library does not work. This matters only if GPIO-based projects are added later.