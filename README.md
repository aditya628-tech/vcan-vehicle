# vcan-vehicle

A small virtual vehicle network. Simulated ECUs written in C++ exchange CAN messages over Linux's virtual CAN interface (`vcan0`), and a logger receives and decodes them. All messages are defined once in a DBC file, and the C++ encoding/decoding code is generated from it.

It runs on a Raspberry Pi 5 and on a Linux PC, either directly or inside a Docker container. No extra hardware is needed. If a CAN board is added later, the same programs can be pointed at a real bus by changing the interface name from `vcan0` to `can0`.

## Milestones

| # | Milestone | State |
|---|---|---|
| 1 | Engine ECU and logger, signals packed by hand | Done |
| 2 | Wheel-speed ECU and a shared DBC file with generated C code | Done |
| 3 | Docker container, so the same project runs on the Pi and on a Linux PC | Done |
| 4 | Log to file, detect missing messages and out-of-range values | Planned |
| 5 | Live web dashboard | Planned |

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

### Milestone 3: Docker container (done)

- Wrote a `Dockerfile` (Ubuntu 24.04) containing the whole toolchain: compiler, CMake, `can-utils`, `iproute2`, and `cantools` in a Python virtual environment at `/opt/venv`.
- Wrote `docker-compose.yml`: the container uses the host network, so it sees the host's `vcan0`, and the project folder is mounted at `/workspace`, so the code is edited on the host and built and run in the container.
- Mapped the container user to user ID 1000, so files created in the container are owned by the normal user on the host.
- Used a separate build folder (`build-docker/`) inside the container, because CMake remembers the absolute path of a build folder and a `build/` folder from the host would conflict.
- Changed `scripts/gen_dbc_code.sh` so it uses the project's `.venv` only when `cantools` is not already on the path.
- Installed Docker on the Raspberry Pi and on the Linux PC, and ran the project in the container on both.

### Milestone 4: Logging and fault detection (planned)

- Save decoded values to a log file with timestamps.
- Detect a message that stops arriving (for example, by stopping one ECU).
- Detect signal values outside the ranges defined in the DBC file.

### Milestone 5: Web dashboard (planned)

- Serve a simple web page that shows live values and a short history graph.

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

`vcan0` is part of the Linux kernel, and a container shares the kernel of its host. So `vcan0` is always created on the host, and a container uses it by running on the host network.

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

## Project structure

```
vcan-vehicle/
├── CMakeLists.txt
├── Dockerfile                   # image with the full toolchain
├── docker-compose.yml           # host network, project mounted at /workspace
├── .dockerignore
├── README.md
├── .gitignore
├── dbc/
│   └── vehicle.dbc              # message and signal definitions (single source of truth)
├── scripts/
│   ├── setup_vcan.sh            # brings up vcan0 on the host (rerun after every reboot)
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
├── .venv/                       # Python environment for native use (not committed)
├── build/                       # native build output (not committed)
└── build-docker/                # build output from inside the container (not committed)
```

## Option A: Run directly on the Raspberry Pi

### Requirements

- Raspberry Pi 5 running Raspberry Pi OS
- `build-essential`, `cmake`, `can-utils`, `python3-venv`
- `cantools` (Python), installed in a virtual environment inside the project

```bash
sudo apt update
sudo apt install -y build-essential cmake can-utils python3-venv

python3 -m venv .venv
source .venv/bin/activate
pip install cantools
```

### Build

Generate the C code from the DBC file (rerun this whenever `dbc/vehicle.dbc` changes), then build:

```bash
./scripts/gen_dbc_code.sh
cmake -S . -B build
cmake --build build
```

### Run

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

## Option B: Run in Docker (Raspberry Pi or Linux PC)

Nothing besides Docker and the virtual CAN module needs to be installed on the machine.

### One-time setup

**1. Install Docker** (Docker's install script; it also installs the Compose plugin):

```bash
curl -fsSL https://get.docker.com -o get-docker.sh
sudo sh get-docker.sh
sudo usermod -aG docker $USER
```

Log out and back in so the `docker` group applies to your session (`id` should list `docker`). Then check:

```bash
docker run --rm hello-world
docker compose version
```

**2. Check that the host kernel has virtual CAN:**

```bash
sudo modprobe vcan
```

If it reports that the module is not found (this can happen on a PC), install the extra kernel modules and retry:

```bash
sudo apt install -y linux-modules-extra-$(uname -r)
sudo modprobe vcan
```

**3. Check the user ID.** `docker-compose.yml` uses `user: "1000:1000"`. Run `id -u` and `id -g`; if the numbers differ, change them in the file.

### Every session

All `docker` commands run on the **host**. The container has no Docker inside it, so `docker compose down` run inside the container gives "command not found".

**1. On the host, create `vcan0`:**

```bash
./scripts/setup_vcan.sh
```

**2. Build the image and start the container** (the first build takes a few minutes):

```bash
docker compose up -d --build
```

**3. Open a shell in the container and build the project:**

```bash
docker exec -it vcan-vehicle bash
./scripts/gen_dbc_code.sh
cmake -S . -B build-docker
cmake --build build-docker
```

The build is only needed once, and again after code or DBC changes.

**4. Run the programs.** Open three shells with `docker exec -it vcan-vehicle bash` and run one program in each:

```bash
./build-docker/logger
./build-docker/engine_ecu
./build-docker/wheel_speed_ecu
```

**5. Stop.** Press Ctrl+C in each program, type `exit` in each container shell, then on the host:

```bash
docker compose down
```

Your files stay on the host, so nothing is lost when the container is removed.

### Prompt guide

- `ubuntu@...:/workspace$` is inside the container.
- `<user>@...:~/...$` is on the host.

## Expected output

Engine lines appear about every 0.1 s and wheel-speed lines about every 0.05 s, interleaved (values will differ):

```
[12.30 s] EngineStatus: 2410.00 rpm, coolant 31.00 C
[12.35 s] WheelSpeeds: FL 48.20  FR 51.80  RL 48.20  RR 51.80 km/h
```

Optional independent check, decoding the raw traffic with only the DBC file (needs `cantools`, so run it in the container or in the `.venv`):

```bash
candump vcan0 | cantools decode dbc/vehicle.dbc
```

With the container running, `candump vcan0` on the host shows the same traffic, which confirms the container uses the host's `vcan0`.

## Useful commands

```bash
cantools dump dbc/vehicle.dbc    # print all messages and signals in the DBC file
ip link show vcan0               # check that the interface is up
cansend vcan0 123#DEADBEEF       # send a single test frame
cangen vcan0                     # send random traffic
candump -l vcan0                 # record traffic to a log file
```

## Troubleshooting

| Problem | Cause and fix |
|---|---|
| `permission denied` connecting to the Docker socket | Your session predates the `docker` group. Run `newgrp docker` for one terminal, or log out and back in. |
| Programs fail on `vcan0` ("No such device") | `vcan0` does not exist on the host. Run `./scripts/setup_vcan.sh` and check with `ip link show vcan0`. |
| `./build-docker/logger: No such file or directory` | The project has not been built in the container yet. Run the build commands in step 3. |
| `docker: command not found` inside the container | Docker commands run on the host. Type `exit` first. |
| CMake complains about a different source or build directory | A build folder was made in another environment. Use `build-docker/` in the container, or delete the old folder. |
| Files owned by root on the host | The `user:` line in `docker-compose.yml` is missing, or its numbers do not match `id -u` and `id -g`. |
| `cantools: command not found` in the container | Rebuild the image: `docker compose build --no-cache`, then `docker compose up -d`. |

## Notes

- Each ECU schedules its sends against a fixed next deadline (`sleep_until`) rather than sleeping a fixed time, so its cycle does not drift. The two ECUs run at different rates, as real ECUs do.
- The DBC file is the single source of truth for the message format. Do not edit the files in `src/generated/`; change the DBC file and rerun `./scripts/gen_dbc_code.sh`.
- Keep native builds (`build/`) and container builds (`build-docker/`) in separate folders, and do not copy either between machines.
- The Pi 5 handles GPIO through the RP1 chip, so the older `RPi.GPIO` library does not work. This matters only if GPIO-based projects are added later.