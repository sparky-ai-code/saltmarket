# Saltmarket

A little grocery on the quay. Run a harbour-town shop in first person: stock the shelves, set prices, work the checkout, hire a crew and drive the delivery truck. Play alone or with up to nine friends on the same network (ten players in a room, phones and PCs together).

![The street, the shop floor, the quay at night and the truck](docs/screenshots.png)

## Download

Get the zip from the [latest release](../../releases/latest), unzip it and run `Saltmarket.exe`. Keep the `assets` folder next to it.

You need Windows 10 or 11 and a graphics driver with OpenGL 3.3. The program isn't code-signed, so Windows may show a warning the first time you run it.

### Android

Open `Saltmarket-android.apk` from the latest CI run (Actions, then the CI run, then the `Saltmarket-android` download) on your phone and allow installs from that source. You need Android 5.0 (API 21) or later with OpenGL ES 3.0, on a 32-bit or 64-bit ARM phone (x86_64 for the emulator). The game starts in landscape. The APK is signed with a debug key unless a release key is supplied to the build.

Phones have a renderer of their own, built for mobile graphics chips: one pass, light worked out per corner, soft drawn shadows, and a picture that gets a little smaller when the phone can't keep up. The phone starts on the lightest graphics. Settings, then Graphics, changes it. Saves stay on the phone.

Settings also has:

- **Joystick**: how far to push the stick before you walk or run.
- **Look around**: how fast dragging turns you. Mouse speed is the PC's own setting.
- **Render distance** (phones and PCs): how far you can see, from 30 m to everything. A shorter distance is less work, and fog hides the edge. Phones start at 80 m.
- **Show FPS**: a small frame counter.

While you play, the phone writes a line that starts with `perf` to logcat every two seconds, with frame times, processor time, draw calls, triangles and resolution. To compare with the full renderer, start the app with `--es saltmarket.mode --classic`. On a PC, `saltmarket --lite` shows the phone graphics.

### Touch controls

- Left half: a joystick. Push it to walk, or to drive the Hermit; push it to the edge to run. Its faint home ring sits bottom left.
- Right half: drag to look.
- Two round buttons bottom right. A is the main action and B the other one, and their words change with what you look at: **Lift**, **Stock** (hold), **Set down**, **Open**, **Set price**, **Sweep** (hold), **Serve**, **Computer**, **Move**, **Take back**, **Turn**, **Place**, **Step away** and more. A fades out when it has nothing to do.
- The money card (top left) is a tap for the office; the clock card (top right) is a tap to pause. Android's Back button also pauses, and works like Esc.
- Driving: the joystick steers and drives, **Brake** is A and **Get out** is B. The lamps come on by themselves in the dark.
- Menus, the office computer and the till take taps and drags, as a mouse would. Dragging scrolls. The price screen has **Clear label** for an empty shelf.
- Not on a phone: horn, camera view and tossing a box. Typing a name opens the phone's keyboard.

Several fingers work at once, so you can walk and look at the same time.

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

In the truck: WASD to drive, Space to brake, L for lamps, H for the horn, V to change view and E to get out. E beside the Hermit takes the wheel if it is free, or else one of two passenger seats; a passenger looks about with the mouse and presses E to get out.

The office sells the long Hermit, a four-wheel pickup with a longer bed: 24 boxes instead of 12, and the same two passenger seats. It goes on once the cab is empty.

## Playing together

Up to ten people (the host and nine friends) on the same network can run a shop together, on PCs and phones.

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

The Android build uses the same sources through `CMakeLists.txt`, the Android NDK and Gradle:

```
python3 tools/make_android_icon.py icon.ico android/app/src/main/res/mipmap-xxxhdpi/ic_launcher.png
gradle --project-dir android :app:assembleRelease
```

It needs the SDK platform 36, build-tools 36.0.0, NDK 27.0.12077973 and CMake 3.22.1. The CI workflow pins all of them, with Gradle 8.11.1 and Android Gradle Plugin 8.9.1. To sign a release build, set `SALTMARKET_KEYSTORE`, `SALTMARKET_STORE_PASSWORD`, `SALTMARKET_KEY_ALIAS` and `SALTMARKET_KEY_PASSWORD`; no key is stored in the repository.

`lan_test host` and then `lan_test` run the two-copy network test on one machine.

### What CI tests

On every push:

- Simulation checks on Linux.
- Ten separate processes in one room on Linux: discovery, join, a killed guest's slot taken by a newcomer, an eleventh player refused, and one shared shop state.
- A Windows build with MinGW-w64, the simulation checks, and the game's self-test on Mesa software OpenGL.
- An Android APK, checked for minSdk 21, the three ABIs, the assets, the signature and the API 21 symbols.
- An x86_64 emulator with KVM: a new shop, a short walk, lifting a box, stocking a shelf, opening the shop and pausing, with no crash or OpenGL error and non-blank pictures. The player starts each step at its spot with the debug extra `saltmarket.spot`; the buttons are real taps.

By hand (`full-tests.yml`): the long emulator run with selling, driving, typing a shop name, backgrounding, force-stop and relaunch.

### Not tested

- **Real phones.** The emulator runs in software, so frame rates, graphics quality and touch feel on real phones are unmeasured. The FPS counter in Settings and the `perf` lines in logcat are there to check this on a phone.
- **Old phones.** The minimum is Android 5.0 with OpenGL ES 3.0 on a 32 or 64-bit ARM phone with about 1 GB of RAM. No emulator run on Android 5.0 or on an 800x480 screen, and no memory measurement on a phone.
- **Phone and PC together.** Not automated: the emulator cannot reach PC discovery, and no Wine run between Windows and Linux is in CI.
- **Selling, driving, typing a name, background and force-stop** are in the manual workflow, not the per-push checks.
- **Menus on a 6-inch phone.** Menu buttons are at least 48 dp; the layout was checked on one emulator screen only.
- **Soft keyboard.** Not tested on a device.

To rebuild the art:

```
blender -b --factory-startup -P tools/build_assets.py -- assets/models.bin
python tools/build_labels.py src/catalog.cpp assets/labels.png preview.png
```

## Licence

[MIT](LICENSE)
