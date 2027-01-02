# Tactical Agent

Native stealth game inspired by Metal Gear Solid on the PlayStation. You are a spy inside a shuttered munitions plant. Reach the south assembly bay and disarm the charge. Stay unseen if you can; the sidearm is a last resort.

The game uses the C++ engine in `../../3d-engine`. Geometry, textures, portraits, sound effects, and music are generated in code.

## Run

On Windows 11, double-click `tactical-agent.exe`. The windowed build toggles fullscreen with F11 or Alt+Enter.

## Build on Windows with Visual Studio 2022

Requirements: Visual Studio 2022 with the Desktop development for C++ workload, CMake, and Git.

```bat
cmake -S . -B build -A x64
cmake --build build --config Release
```

The executable is `build\bin\tactical-agent.exe`.

## Build with MinGW-w64

```bash
cmake -S . -B build-mingw -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw
```

The Windows executable is statically linked where practical so it can be copied on its own.

## Build on Linux

```bash
sudo apt-get install cmake g++ libgl1-mesa-dev libx11-dev libxcursor-dev libxi-dev libxinerama-dev libxrandr-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/bin/tactical-agent
```

## Controls

| Action | Keys |
| --- | --- |
| Move | WASD or arrow keys |
| Walk / sneak | Shift |
| Crouch / crawl | C |
| Fire | Space |
| Interact / hold to disarm | E |
| Knock on a wall | F |
| First-person view | V |
| Use ration | Q |
| Pause | Tab or Esc |
| Restart | R |
| Mute | M |
| CRT / scanlines | F2 |
| Fullscreen | F11 or Alt+Enter |

A gamepad is supported as a bonus: left stick moves, A fires, B interacts, X knocks, Y toggles first-person, Start pauses.

## Mission

1. Read the codec briefing.
2. Cross the factory by the warehouse / catwalk route or the west service hall and crawl vents.
3. Avoid guard vision cones. Walls and crates break sight.
4. Suspicion shows as a yellow marker, then alert. Radar jams during alert and evasion.
5. Knock on walls to lure a patrol. Walk or crouch to stay quiet. Metal floors and running carry farther.
6. Hold E at the blinking charge to disarm it.

Gunshots alert nearby guards unless the suppressor pickup is attached. Ammunition is limited. Rations restore health. If health reaches zero, the continue screen appears. If the mission timer expires, the run is lost.

## Test hook

The executable can run a scripted session and dump state:

```bash
./build/bin/tactical-agent --test-script games/tactical-agent/e2e/boot.txt --dump-state /tmp/state.txt --screenshot /tmp/shot.png
```

`--test` or `--skip-briefing` starts in play mode. End-to-end tests launch the real binary:

```bash
xvfb-run -a ctest --test-dir build --output-on-failure
python3 games/tactical-agent/e2e/run_e2e.py ./build/bin/tactical-agent
```

## Design notes

- Camera is a close high-angle follow camera, with corridor, wall-hug peek, and first-person views.
- Characters are procedural low-poly humanoids with a sneaking-suit operative and arctic-camo guards, UV-mapped painted textures, and jointed animation.
- Rendering uses a 320x240 framebuffer, nearest upscale, vertex snapping, affine textures, dithering, and 15-bit color.
- Guards patrol with A* pathfinding, see with vision cones and line of sight, hear footsteps and gunfire, and move through suspicion, alert, search, evasion, and caution.
- The factory has two routes to the bomb: catwalks over the floor, and west vents that force a crawl.

## Known limitations

- One factory layout, one bomb, no weapon variety beyond the optional suppressor.
- Guard combat is hitscan with a simple accuracy roll.
- Catwalk guards path on the same 2D nav grid as floor guards; height is applied after movement.
- Audio needs a working output device; the game still runs if audio init fails.
- Linux is a development target. The shipping build is the Windows 11 x64 executable.
