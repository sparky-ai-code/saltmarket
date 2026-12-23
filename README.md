# Saltmarket

A little grocery on the quay. Run a harbour-town shop in first person: stock the shelves, set prices, work the checkout, hire a crew and drive the delivery truck. Play alone or with up to three friends on the same network.

![The street, the shop floor, the quay at night and the truck](docs/screenshots.png)

## Download

Get the zip from the [latest release](../../releases/latest), unzip it and run `Saltmarket.exe`. Keep the `assets` folder next to it.

You need Windows 10 or 11 and a graphics driver with OpenGL 3.3. The program isn't code-signed, so Windows may show a warning the first time you run it.

If the picture looks wrong or stays slow, run `Safe mode.bat`, which uses the plainest graphics. The game also lowers its own graphics setting when a PC can't keep up. If it still looks wrong, `Documents\Saltmarket\log.txt` names the graphics card and driver. Please include it when you report the problem.

## Your first day

1. Lift a delivery box and hold the left button on a shelf to stock it.
2. Press **E** on the window sign to open.
3. Press **E** at the checkout, click each item, then take the money.
4. Order more stock at the office desk.
5. After closing time, press **E** on the sign to end the day.

## Controls

| Key | On foot |
| --- | --- |
| WASD, Shift, mouse | Walk, run, look |
| Left click | Lift a box, put goods on a shelf |
| Right click | Take goods back |
| E | Use |
| G, F, Q | Put a box down, toss it, open it |
| M, then R or wheel | Move furniture, turn it |
| X | Clear a shelf label, or sell furniture you are moving |
| B or Tab | Office computer |
| Esc, F11 | Pause, full screen |

In the truck: WASD to drive, Space to brake, L for lamps, H for the horn, V to change view and E to get out.

## Playing together

Up to four people on the same network can run a shop together.

1. The host opens a shop, presses **Esc** and picks **Invite friends**.
2. Friends pick **Join a friend**. The shop appears in the list by itself.
3. Pick **Join**.

If the host's pause menu says Windows is blocking friends, pick **Let friends in** and agree when Windows asks. This lets PCs on the same network reach this copy of the game. Everyone needs the same version. Two copies have been tested together on one PC, but not yet across two PCs.

## How it's made

C++20 and OpenGL with no game engine. The window, sound, networking and text use plain Windows APIs. The models are built by a Blender script and the product labels by a Python script. All sound effects and music are generated when the game starts.

To build it you need CMake, Ninja and MinGW-w64 GCC:

```
cmake -S . -B build -G Ninja
cmake --build build
```

The game ends up in `build/saltmarket.exe`. If CMake complains about long paths, build in a folder with a short path. Run `sim_test day`, `staff`, `save` and `rules` for the simulation tests, and `saltmarket --selftest` for a scripted play-through.

To rebuild the art:

```
blender -b --factory-startup -P tools/build_assets.py -- assets/models.bin
python tools/build_labels.py src/catalog.cpp assets/labels.png preview.png
```

## Licence

[MIT](LICENSE)
