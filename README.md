# CHRONODRIFT

[![CI](https://github.com/birthdates/chronodrift/actions/workflows/ci.yml/badge.svg)](https://github.com/birthdates/chronodrift/actions/workflows/ci.yml)
![License: GPL-3.0](https://img.shields.io/badge/License-GPLv3-blue.svg)
![Language: C99](https://img.shields.io/badge/C-99-0ea5e9.svg)

A **2D time-rewind tactical arena & puzzle-action game** powered by a zero-dependency **C99 deterministic game engine** with a built-in POSIX HTTP/JSON bridge, an **HTML5 Canvas UI**, and a **C software framebuffer renderer**.

Hold **R** to rewind up to 10 seconds through the circular `ChronoBuffer`. Press **E** to spawn a **Chrono Echo**—a ghostly past self that replays your recorded path to hold pressure plates, unlock dual-channel gates, and outmaneuver laser turrets.

## Previews

| Sector 01: Echo Threshold | Sector 03: Twin Lock Puzzle | Sector 02: Rewind Timeline |
| :---: | :---: | :---: |
| ![Gameplay](docs/screenshots/gameplay.png) | ![Echo Puzzle](docs/screenshots/echo_puzzle.png) | ![Rewind Timeline](docs/screenshots/rewind_timeline.png) |

*Rendered directly from the C99 software framebuffer (`src/render_ppm.c`).*

## Quick Start

```bash
make run
```

Then open **http://127.0.0.1:8080** in your browser.

### Other Commands

```bash
make test     # Compile and run the C99 engine unit test suite (8 suites)
make all      # Build the chronodrift binary (-std=c99 -O2 -Wall -Wextra -Wpedantic)
make clean    # Remove compiled binaries and temporary .ppm files
```

## Controls

| Key | Action |
| :--- | :--- |
| `W` `A` `S` `D` / Arrows | Move |
| `Space` | Dash (brief invulnerability through hazards & beams) |
| `E` | Spawn a Chrono Echo clone from your recent movement |
| `R` (hold) | Rewind time through the 600-tick `ChronoBuffer` |
| `1` – `5` | Jump directly to Sector 01–05 |

## Features

- **Zero-Dependency C99 Engine (`src/engine.c`, `include/chronodrift.h`)**: Fixed-timestep 60 Hz simulation, circle-vs-AABB sliding collision, raycasted line-of-sight and wall-occluded laser beams, particles, hitstop, and screen shake metadata.
- **Circular `ChronoBuffer` Time Rewind**: Stores full 600-frame snapshots (10 seconds at 60 Hz) for deterministic frame-by-frame rewind.
- **Chrono Echo Clones**: Records player trajectories and replays up to 4 concurrent ghosts that trigger pressure plates simultaneously.
- **5 Sectors Including Procedural Drift (`src/levels.c`)**: Four handcrafted tactical puzzle arenas plus a seeded `xorshift32` procedural sector.
- **3 Enemy Archetypes**: Patrol Sentinels, wall-occluded rotating Laser Turrets, and line-of-sight Seekers.
- **Built-in HTTP/JSON Server (`src/server.c`)**: Serves the HTML5 Canvas frontend and exposes `/api/state`, `/api/step`, `/api/level`, and `/api/reset` over localhost using POSIX sockets.
- **C Software Renderer (`src/render_ppm.c`)**: Anti-aliased circle/line/rect software rasterizer outputting PPM P6 previews for headless verification and CI.

## Project Layout

```text
chronodrift/
├── include/chronodrift.h      # Public C99 engine API & data structures
├── src/
│   ├── engine.c               # Simulation, ChronoBuffer, Echo replay, raycasting, JSON
│   ├── levels.c               # 4 handcrafted sectors + procedural generator
│   ├── render_ppm.c           # C99 software framebuffer renderer
│   ├── server.c               # Lightweight POSIX HTTP/JSON bridge
│   └── main.c                 # Entry point (--port / --preview)
├── web/
│   ├── index.html             # Game shell & HUD
│   ├── style.css              # Dark synth-tactical styling
│   └── app.js                 # HTML5 Canvas client driving the C engine
├── tests/test_engine.c        # Comprehensive C99 unit tests
├── docs/screenshots/          # Rendered preview images
├── .github/workflows/ci.yml   # GitHub Actions build & test workflow
├── Makefile
└── LICENSE                    # GNU GPL v3.0
```

## License

Licensed under the [GNU General Public License v3.0 (GPL-3.0)](LICENSE).
