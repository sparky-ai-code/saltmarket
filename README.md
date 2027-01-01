# Saltmarket

A little grocery on the quay. Run a harbour-town shop in first person: stock the shelves, set prices, work the checkout, hire a crew and drive the delivery truck. Play alone or with up to three friends on the same network.

![The street, the shop floor, the quay at night and the truck](docs/screenshots.png)

## Download

Get the zip from the [latest release](../../releases/latest), unzip it and run `Saltmarket.exe`. Keep the `assets` folder next to it.

You need Windows 10 or 11 and a graphics driver with OpenGL 3.3. The program isn't code-signed, so Windows may show a warning the first time you run it.

### Android

Open `Saltmarket-android.apk` from the latest CI run (Actions, then the CI run, then the `Saltmarket-android` download) on your phone and allow installs from that source. You need Android 8.0 (API 26) or later with OpenGL ES 3.0, on an arm64 or x86_64 phone. The game starts in landscape. The APK is signed with a debug key unless a release key is supplied to the build.

The phone starts on the lightest graphics. Settings, then Graphics, changes it. Saves stay on the phone.

### Touch controls

- Left half: a stick that appears where you touch. Push it to walk, or to drive the Hermit.
- Right half: drag to look.
- Buttons in the bottom right show only what you can do right now, with their names, for example **Use**, **Tap** (lift, put on a shelf, hold to stock), **Alt tap** (take back), **Set down**, **Toss**, **Open**, **Move**, **Turn**, **Clear**, **Office**. Bottom left: **Pause** and **Run** (hold).
- In the truck the buttons are **Brake**, **Lamps**, **Horn**, **View** and **Use** (get out).
- Menus, the office computer and the till take taps and drags, as a mouse would. Dragging scrolls.
- Typing a name opens the phone's keyboard. Android's Back button works like Esc.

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

The Android build uses the same sources through `CMakeLists.txt`, the Android NDK and Gradle:

```
python3 tools/make_android_icon.py icon.ico android/app/src/main/res/mipmap-xxxhdpi/ic_launcher.png
gradle --project-dir android :app:assembleRelease
```

It needs the SDK platform 36, build-tools 36.0.0, NDK 27.0.12077973 and CMake 3.22.1. The CI workflow pins all of them, with Gradle 8.11.1 and Android Gradle Plugin 8.9.1. To sign a release build, set `SALTMARKET_KEYSTORE`, `SALTMARKET_STORE_PASSWORD`, `SALTMARKET_KEY_ALIAS` and `SALTMARKET_KEY_PASSWORD`; no key is stored in the repository.

`lan_test host` and then `lan_test` run the two-copy network test on one machine.

### What CI tests

- Simulation checks on Linux and Windows, and the LAN test between two processes on Linux.
- A Windows build with MinGW-w64, then the game's self-test on Mesa software OpenGL.
- An Android APK, checked for both ABIs, the assets and the signature.
- The APK on an x86_64 emulator with KVM: the in-app self-test, then the real screens driven by touch (menus, office, pause, walking, looking, background, force-stop and relaunch with the save), with picture and crash checks.

### Not tested on a real phone

The emulator runs in software, so frame rates and graphics quality on real phones are unmeasured. The emulator test does not lift or stock boxes by touch, and it does not play with a phone and a PC on the same network. Menu buttons are about 25 dp tall on a 6-inch phone; only the in-game buttons meet the 48 dp target. The soft keyboard was not tested on a device.

To rebuild the art:

```
blender -b --factory-startup -P tools/build_assets.py -- assets/models.bin
python tools/build_labels.py src/catalog.cpp assets/labels.png preview.png
```

## Licence

[MIT](LICENSE)
