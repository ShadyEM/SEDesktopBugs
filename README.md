# SE Desktop Bugs

[![A laptop with spiders, cockroaches and ants all over its cracked screen, and a hammer coming down on them](https://split-e.net/images/og-desktopbugs.jpg)](https://split-e.net/desktopbugs/)

**[Try it in your browser, and watch the trailer](https://split-e.net/desktopbugs/)**: these bugs and tools, on a 3D laptop drawn live.

Creepy things that happen on top of your desktop, on Windows, Mac and Linux. Clicks go straight through
them until you grab a tool, and nothing on the desktop is really changed. It is free and open source:
take the code and play with it.

- **Ants** walk over your windows, carry off crumbs of real pixels, and march in lines.
- **Spiders** prowl, wait and hop, and let themselves down on a thread from the top of the screen
  or from the window you work in. Drag the window and the spider comes along.
- **Cockroaches** dash, freeze and feel around, and crawl under the window you work in with only
  their feelers sticking out. Move or close it and they scatter.
- **Flies** sit, rub their legs and zigzag through the air. They leave when the mouse comes near.
- **Blood** drips from the top of the screen and from the window you work in, with splats, spray,
  smears and handprints. It dries, and moves along with the window. Wipe it off with the mouse.
- **Rain** runs down as if the screen were a window, and shows the desktop upside down in each drop.
- **Cracks** spread bit by bit until pieces of the desktop fall out. Then it mends, and starts over.
- **All together** lets every kind of bug out with its own settings, and the spiders hunt the ants
  and flies.

Had enough of them? Grab the **hammer**, the **drill** or the **fly racket**, from the settings or the tray icon's menu.
The hammer and the drill kill whatever bug they hit and break the desktop around it. Click to swing the hammer,
hold the button to keep going or to run the drill. The racket is electric: click to swat, or hold the button and
sweep. It fries every bug it touches and leaves the desktop whole. The wheel changes tools; the right button or
Esc puts them away, and then the desktop mends. While you hold a tool, clicks do not reach your windows.

On Windows the desktop itself can turn into something else too, with the bugs or without them. Tick **Material** and pick
**brushed metal** or **wood**, with everything on the screen cut into it, or **water**, where the mouse leaves ripples
and a click makes a splash. **Water and toys** has a duck, a ball, a ring and a buoy floating on it, which bob and drift with the waves. You
keep working in it as usual: it is all still live.

Everything makes a noise. The Sound slider sets how loud, and 0 turns it off.

## Download

Everything is on the [latest release](https://github.com/ShadyEM/SEDesktopBugs/releases/latest) page.

- **Windows 10 (2004 or newer) and 11 (64-bit):** `SEDesktopBugs-windows-x64.exe`. Open it; there is nothing to install.
  It is not signed, so Windows may show "Windows protected your PC". Press **More info**, then **Run anyway**.
- **macOS 13 or later, Apple silicon and Intel:** `SEDesktopBugs-mac.zip`. Unpack it and open the app.
  It is not notarized, so macOS blocks it the first time. Then go to System Settings, Privacy & Security, and
  press **Open Anyway**. It also asks for permission to record the screen, which is how the bugs see your desktop.
- **Linux (64-bit PC):** `SEDesktopBugs-linux-x86_64.tar.gz`. Unpack it and run the program in it. It needs an
  X11 session with a compositor, GTK 3 and glibc 2.38 or newer, such as Ubuntu 24.04 with "Ubuntu on Xorg".

## Using it

The app sits in the tray. Click its scarab for the settings: the mode, and for
each kind how many, their size, activity, types, colors, how often they do what they are known
for, how they move and what they think of the mouse.
Closing the window leaves the app in the tray, with the bugs out or not. Quit is in the window and in the
tray icon's menu. It can start with the system, in the tray and as you left it. `--tray` starts it
without the window.

It is all left out of screenshots and recordings unless you turn that on in the settings. On Linux it always shows in them.
With a material on it never does: the material is made from a picture of the screen, which must not show the material.

## Building

On Windows, open `SEDesktopBugs.sln` in Visual Studio 2022 and build `Release|x64`. There is nothing to install.
On a Mac or on Linux, use CMake: see `SEDesktopBugs/platform/mac/PORTING.md` and `SEDesktopBugs/platform/linux/PORTING.md`.

`SEDesktopBugs/header` and `SEDesktopBugs/source` are the same everywhere and know nothing of the system. What
each system does in its own way is in `SEDesktopBugs/platform/<name>`: the overlay, the capture, the settings
window, where settings are kept, and the way to the speakers.

## How it works

- `Desktop/SEDesktopCapture` ( here and below, as on Windows ) reads the screen as pixels with DXGI desktop duplication, copying
  back only what changed, about ten times a second.
- `Desktop/SECanvas` is a CPU pixel buffer that uploads only the tiles that were drawn on.
- `Desktop/SEDesktop` shows the canvas in a transparent, click-through DirectComposition window
  that is excluded from capture, so the bugs never read their own pixels.
- `Desktop/SEBodySprite` turns a formula for the height and color of a body into pixels with
  slopes, so that the light stays in the upper left while the creature turns.
- `Desktop/SEFilm` knows how thick liquid lies on each pixel; `Modes/SELiquid` runs and lights it.
- `Modes/SEMode` is what a new mode implements. `Modes/SECrawler` and `Modes/SELegs`
  are the base for lifelike ones: feet stay planted while the body moves over them.
- `Modes/SEToolbox` is the hammer, the drill and the racket, on top of any mode. `Modes/SEHunt` carries what they
  hit to the bugs, and the dead back.
- `Sound/SESoundMaker` works every sound out from noise and sine waves at the start, so there are no
  sound files. `Sound/SESounds` plays them with XAudio2.
- `Desktop/SEMaterialPass` ( Windows only ) draws the live desktop again on the graphics card as metal, wood or water, and puts the
  canvas on top. `Desktop/SEWater` works the waves out, `Modes/SEPool` lets the mouse and the toys make them, and
  `Desktop/SEToyPass` draws the toys.
- `App/SEBugs` runs the mode on its own thread; `App/SEMainWindow` is the window and tray icon.

On Windows the settings are in `HKEY_CURRENT_USER\Software\SEDesktopBugs`.

## Limits

Only the primary monitor, and it cannot read the pixels of a rotated one.

## License

MIT, see [LICENSE](LICENSE).
