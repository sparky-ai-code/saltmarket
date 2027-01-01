SALTMARKET
A little grocery on the quay. Run Saltmarket.exe (keep the assets folder next to it).

Your first day
  1. Lift a delivery box and hold the left button on a shelf to stock it.
  2. Press E on the window sign to open.
  3. Press E at the checkout, click each item, then take the money.
  4. Order more stock at the office desk (or press B).
  5. After closing time, press E on the sign to end the day.

On foot
  WASD walk, Shift run, mouse look
  Left click   lift a box, put goods on a shelf
  Right click  take goods back
  E use    G put box down    F toss    Q open box
  M move or sell furniture    R or wheel turn it    X clear a label
  B or Tab office computer    Esc pause    F11 full screen

In the Hermit (the truck)
  WASD drive, Space brake, L lamps, H horn, V view, E get out

Playing with friends (up to 10, PC and Android together, same network, same version of the game)
  Host: Esc, Invite friends.
  Friends: Join a friend, then pick the shop when it appears.
  If the pause menu says Windows is blocking friends, pick "Let friends in"
  and agree when Windows asks.

Saves are in Documents\Saltmarket. Needs Windows 10 or 11 and OpenGL 3.3.
If it runs slowly, choose Settings, Graphics, Fast.
If the picture looks wrong, run "Safe mode.bat". If that does not help, send
Documents\Saltmarket\log.txt, which names the graphics card and driver.

Building from source (in the saltmarket folder)
  cmake -S . -B <short path> -G Ninja
  cmake --build <short path>
  Models:  blender -b --factory-startup -P tools/build_assets.py -- assets/models.bin
  Labels:  python tools/build_labels.py src/catalog.cpp assets/labels.png preview.png
