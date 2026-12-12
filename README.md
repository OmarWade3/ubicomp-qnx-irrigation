# Real-Time Concurrency on QNX Neutrino: Secure Smart Irrigation (SIL)

SCSE 3143 Ubiquitous Computing, Group Assignment: Real-Time Concurrency Programming with QNX RTOS (Software-in-the-Loop)

A multi-process, multi-threaded C prototype that runs on a QNX Neutrino 8.0 virtual target. No hardware is used: sensors, actuators and faults are simulated. It demonstrates how QNX mechanisms resolve concurrency problems and keep an actuator inside its deadline.

## 1. Application and SDG

- **SDG:** SDG 2 Zero Hunger (primary), SDG 13 Climate Action (supporting)
- **Base publication:** Mourikis, A. I., Polenakis, I., Sarantidis, C., Kalamatianos, R., & Karydis, I. (2026). A trust-boundary reference architecture for secure cyber-physical agriculture: Design and software-based proof-of-concept for smart irrigation. *Sensors*, 26(20), 6545.
- **Adapted from the paper:**
  - IoT edge layer: soil, flow and pressure sensing and a valve actuator behind a local controller.
  - Security: message integrity, freshness (TTL) and replay protection through sequence numbers.
- **Simplifications:** the integrity check is a keyed FNV-1a checksum, not HMAC-SHA-256. Boot-epoch checks, provenance (PROV-O) and a SAFESTATE fail-closed mode are not implemented.

## 2. Architecture

Three QNX processes on a single-core target.

| Process | Thread | Priority (SCHED_FIFO) | Release | Role |
|---|---|---|---|---|
| `sensor_node` | actuator | 50 | event (condition variable) | Hard real-time valve response, logs response time |
| | watchdog | 45 | 200 ms | Reports a stalled sensor |
| | breach injector | 40 | 1 s | Generates threshold breaches |
| | CPU hog (stress) | 35 | 100 ms | Medium-priority CPU load |
| | sensor | 30 | 100 ms (timer pulse) | Samples soil, flow, pressure; sends to broker |
| | sequence racer | 30 | 20 ms | Second user of the sequence counter (race demo) |
| | analytics | 10 | ~10 ms | Low-priority lock holder (inversion demo) |
| `broker` | main loop | default | event (`MsgReceive`) | Checks checksum, sequence number and TTL |
| `telemetry_client` | main loop | default | 1 s | Queries broker, sends JSON over UDP to host |

Communication between processes uses QNX native synchronous message passing (`name_attach`, `name_open`, `MsgSend`, `MsgReceive`, `MsgReply`). The broker also handles `_IO_CONNECT` and `_PULSE_CODE_DISCONNECT`. Threads inside `sensor_node` synchronise with mutexes and a condition variable.

## 3. Real-time parameters

| Task | Period Ti | WCET Ci | Deadline Di | Priority Pi |
|---|---|---|---|---|
| actuator_ctrl | event (about 1/s injected) | about 2 ms (observed) | 20 ms | 50 |
| watchdog | 200 ms | < 0.1 ms (estimated) | 200 ms | 45 |
| sensor_node | 100 ms | [FILL] ms (observed) | 100 ms | 30 |
| ipc_security_broker | event-driven | [FILL] ms (observed) | 50 ms | default |
| telemetry_client | 1000 ms | < 5 ms (estimated) | 1000 ms | default |

- Freshness window (TTL): 500 ms. [FILL: replace with the paper's value if it differs, and update `TTL_NS` in `include/common.h`.]
- "Observed" values are maxima from single 60 s runs, not analytical bounds. Runs under tracing are slower and are not used for these numbers.

## 4. Concurrency problems demonstrated

Each problem has a **baseline** mode (problem present) and a **fixed** mode (QNX resolution).

1. **Priority inversion.** The priority-10 analytics thread holds `state_lock` for 8 ms. The priority-35 hog preempts it, so the priority-50 actuator stays blocked.
   Fix: `PTHREAD_PRIO_INHERIT` on `state_lock`.
2. **Race condition.** Two threads update the sequence counter. Baseline reads, yields and writes without a lock, producing duplicate sequence numbers that the broker rejects as replays.
   Fix: mutex around the counter update.
3. **Deadlock** (`deadlock` mode). Two threads take two locks in opposite order. Timed locks detect the stall and print `DEADLOCK detected`.
   Fix: both threads use the same lock order.

## 5. Results

Actuator deadline: 20 ms. Both runs last 60 s and give 69 actuations.

| Run | Deadline misses | Max actuator response |
|---|---|---|
| Baseline (`PTHREAD_PRIO_NONE`, unprotected counter) | 8 / 69 | [FILL] ms |
| Fixed (`PTHREAD_PRIO_INHERIT`, protected counter) | 0 / 69 | [FILL] ms |

- Broker `replay` counter on the host dashboard: baseline [FILL], fixed [FILL].
- Raw data: `results/wcet_baseline.csv`, `results/wcet_fixed.csv`. Plot: `results/latency_plot.png`.
- Fault-injection results (fixed mode, one run each): checksum `bad_chk` = [FILL], replay `replay` = [FILL], stale timestamp `ttl` = [FILL], sensor stall = watchdog warning printed.
- Kernel traces (`.kev`) were captured with `tracelogger`. They are large, so they are kept out of Git and included in the submission zip. [FILL: say whether the actuator blocking is visible in them.]

## 6. Repository layout

```
include/common.h        message format, checksum, TTL, broker name
include/shared.h        declarations shared by the sensor_node source files
src/sensor_node.c       main, sensor thread, timer, noise, fault injection, sequence counter
src/actuator.c          actuator thread, watchdog thread
src/stress.c            analytics lock holder, CPU hog, breach injector, deadlock threads
src/broker.c            IPC security broker
src/telemetry_client.c  broker query and JSON/UDP bridge
host/dashboard.py       Windows UDP listener that prints telemetry
host/plot.py            latency plot from the CSV results
results/                CSV timing logs and plot
Makefile                build for the QNX target
```

## 7. Environment

- QNX Software Development Platform 8.0 (Build 141) on Windows 11
- QNX virtual target created with `mkqnximage`, run in VirtualBox with **1 CPU core** (inversion is only visible on a single core)
- Network: NAT with SSH forwarded to host port 2222. The SSH client needs `-c aes128-ctr -o MACs=hmac-sha2-256` (or an equivalent `~/.ssh/config` entry) to avoid a "Corrupted MAC" error.

## 8. Build

In a Windows **Command Prompt** (not PowerShell):

```
cd C:\Users\User\qnx800
qnxsdp-env.bat
cd C:\ubicomp
make
```

If `make` is unavailable:

```
qcc -Vgcc_ntox86_64 -Iinclude -o broker src\broker.c
qcc -Vgcc_ntox86_64 -Iinclude -o sensor_node src\sensor_node.c src\actuator.c src\stress.c
qcc -Vgcc_ntox86_64 -Iinclude -o telemetry_client src\telemetry_client.c -lsocket
```

## 9. Run

Copy the binaries to the target from PowerShell, then run as **root** (needed for the SCHED_FIFO priorities):

```
scp broker sensor_node