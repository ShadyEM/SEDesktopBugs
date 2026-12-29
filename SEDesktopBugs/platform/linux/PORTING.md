# SE Desktop Bugs on Linux

An X11 session with a compositor, such as GNOME on Xorg.

## Building

On Ubuntu 24.04:

```
sudo apt install cmake g++ pkg-config libgtk-3-dev libpulse-dev libxext-dev libxfixes-dev libxrandr-dev libxrender-dev libxcomposite-dev libxdamage-dev
cmake -S . -B build
cmake --build build
build/bin/SEDesktopBugs
```

The tray icon uses `libayatana-appindicator3.so.1`, which is looked for when the app starts and is not needed to
build. Without it there is no icon, and starting the app again brings its window back.

`cmake --build build --target SEDesktopTest && build/bin/SEDesktopTest` puts a few magenta squares over the
desktop for some seconds and checks the overlay and the capture. It saves no pictures.

## How it differs from Windows

- `Desktop/SEDesktop` is an ARGB window above everything, with an empty input shape so that clicks go through.
  It is one row taller than the monitor, because GNOME takes a window that fits exactly for a full screen game
  and hides its panels. Esc is a key grab, only while a tool is held.
- `Desktop/SEDesktopCapture` cannot ask X11 to leave the overlay out. It puts the picture together from the
  pixmaps of all other windows ( XComposite ), in their order, and only where XDamage says that something changed,
  ten times a second on a thread of its own. The wallpaper, the desktop icons and GNOME's own panels belong to no
  window that could be read this way. They come from the screen, only where no window and nothing of the overlay
  is or was in the last 150 ms, one strip at a time.
- `Sound/SESounds` plays what the shared `SESoundMixer` mixes, through PulseAudio or PipeWire in its place.
- `App/SEMainWindow` is a GTK 3 window. The icon is part of the program; the panel gets a copy in `~/.cache/SEDesktopBugs`.
- Settings are in `~/.config/SEDesktopBugs/settings.ini`. Starting with the system is `~/.config/autostart/SEDesktopBugs.desktop`.

## Tried on Ubuntu 24.04, GNOME 46 on Xorg, one monitor of 3840 x 2160 at 200%

- Works, checked by programs: every mode runs; the capture never has the overlay in it, and follows a window that
  opens, changes, moves and closes; the panel stays; clicks go through without a tool and stay with one; the wheel,
  the right button and Esc; closing the window; the tray menu's Stop, Start, more ants and Quit; `--tray`; starting a
  second time; settings that stay; the entry for starting with the system, in a temporary folder; a sound stream that plays.
- Close to 60 frames a second. Most of the work is the drawing in shared code; showing and capturing add
  about 1.6 ms a frame on the bugs' thread.
- Not tried yet: signing in with it turned on, how it sounds, video and games below it, several monitors, changing the
  resolution while it runs, other desktops than GNOME, a desktop without tray icons.

## Limits

- X11 shows every window in screenshots and recordings, so that option is always on and cannot be changed.
- Only the primary monitor.
- Without a compositor there is no transparency. The app then waits until there is one.
- Wayland is not done and not tried. There the overlay goes through XWayland and the bugs are blind.
- Wallpaper that a window has covered since the start, and that the overlay covers when the window goes away, keeps
  the old picture until the overlay is gone from there.

## Shared code

Nothing in it was changed for Linux.
