# PredictionRouting

A lightweight fault-tolerant edge prediction system written in C++17 with TCP/IP networking.

## What It Does

- `prediction_coordinator` owns the task queue and requeues in-flight work when a node disappears.
- `prediction_node` connects as a separate process, receives tasks, runs inference, and sends results back.
- Heartbeats let the coordinator detect dead nodes and recover their work.
- The node uses a pluggable inference interface so a real model backend can be injected later.

## Project Layout

- [include/predictionrouting/common.hpp](include/predictionrouting/common.hpp) shared types and logging helpers.
- [include/predictionrouting/protocol.hpp](include/predictionrouting/protocol.hpp) message parsing and retry helpers.
- [include/predictionrouting/inference.hpp](include/predictionrouting/inference.hpp) inference interface and plugin loader.
- [include/predictionrouting/tcp.hpp](include/predictionrouting/tcp.hpp) TCP socket abstractions.
- [src/coordinator_main.cpp](src/coordinator_main.cpp) coordinator entry point.
- [src/node_main.cpp](src/node_main.cpp) node entry point.
- [plugins/sample_inference_plugin.cpp](plugins/sample_inference_plugin.cpp) sample shared-library inference backend.
- [.vscode/launch.json](.vscode/launch.json) VS Code launch configs for the full cluster.

## Build

This project targets standard CMake + C++17.

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

The build also produces a sample plugin library named `predictionrouting_sample_plugin`.

## Run

Start the coordinator first:

```bash
./build/prediction_coordinator --port 5050 --tasks 24
```

Then launch one or more nodes in separate shells:

```bash
./build/prediction_node --id 0 --port 5050
./build/prediction_node --id 1 --port 5050 --fail-node 1 --fail-after 3
```

Useful flags:

- `--port <port>` TCP port, default `5050`
- `--id <id>` node identifier, default `0`
- `--tasks <count>` number of tasks for the coordinator, default `24`
- `--fail-node <id>` node that will simulate a crash, default `1`
- `--fail-after <count>` tasks processed before the chosen node fails, default `3`
- `--no-failure` disable the simulated node failure

## Inference Plugin Hook

Set `PREDICTION_ROUTING_MODEL_PLUGIN` to point at a shared library that exports:

- `predictionrouting_create_inference_engine`
- `predictionrouting_destroy_inference_engine`

If the plugin cannot be loaded, the node falls back to the built-in linear scorer.

## VS Code

Open the launch profile named `PredictionRouting: Full Cluster` to start the coordinator and two nodes together. The launch configs set `PREDICTION_ROUTING_MODEL_PLUGIN` to the sample plugin by default, so you can debug the plugin path immediately after building.

## Notes

- The current runtime is still a simulation, but the control flow matches a realistic coordinator/worker topology.
- The protocol and retry helpers are separated so they can be tested without sockets.
