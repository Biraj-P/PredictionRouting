# PredictionRouting

A lightweight fault-tolerant edge prediction simulator written in C++ with TCP/IP networking.

## What it does

- Starts one coordinator that owns the pending prediction work queue.
- Launches several simulated edge nodes that connect over TCP, request work, and send prediction results back.
- Uses heartbeats and connection monitoring to requeue in-flight tasks if a node drops.
- Demonstrates a modular object-oriented layout for networking, scheduling, and worker behavior.

## Project layout

- `include/predictionrouting/common.hpp` shared types, parsing helpers, logging, and fake prediction logic.
- `include/predictionrouting/tcp.hpp` TCP socket abstractions and platform hooks.
- `include/predictionrouting/coordinator.hpp` coordinator/scheduler interface.
- `include/predictionrouting/edge_node.hpp` simulated worker interface.
- `src/` concrete implementations.

## Build

This project targets standard CMake + C++17.

```bash
cmake -S . -B build
cmake --build build --config Release
```

On Linux, the binary links against pthread automatically through CMake. On Windows, it also links against Winsock.

## Run

```bash
./build/prediction_routing_sim --nodes 4 --tasks 24 --fail-node 1 --fail-after 3
```

Useful flags:

- `--port <port>` coordinator TCP port, default `5050`
- `--nodes <count>` number of worker nodes, default `4`
- `--tasks <count>` number of prediction tasks, default `24`
- `--fail-node <id>` node that will simulate a crash, default `1`
- `--fail-after <count>` tasks processed before the chosen node fails, default `3`
- `--no-failure` disable the simulated node failure

## Notes

- The socket wrapper is intentionally small and direct so it is easy to replace with a richer networking stack later.
- The current runtime is a simulation, but the message flow matches a realistic coordinator/worker pattern.
