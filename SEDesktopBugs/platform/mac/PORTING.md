# SE Desktop Bugs on the Mac

macOS 13 or later, Apple silicon and Intel.

## Building

Needs Xcode and CMake.

```
cmake -S . -B build
cmake --build build
open "build/SE Desktop Bugs.app"
```

macOS asks for permission to record the screen, which is how the bugs see the desktop. Allow it in
System Settings, Privacy & Security, then open the app again. Without it they come out all the same,
but blind.

The app is signed ad hoc unless told otherwise, and macOS then forgets the permission with every build.
To keep it, sign with a certificate of your own: `cmake -S . -B build -DSE_SIGN_IDENTITY="Apple Development"`.

## How it differs from Windows

- `Desktop/SEDesktop` shows the canvas with Metal in a panel above everything else. AppKit only works on
  the main thread, so `App/SEMainThread` hands work over from the bugs' thread.
- `Desktop/SEDesktopCapture` reads the screen with ScreenCaptureKit, ten times a second. It leaves the
  overlay out even when that is shown in screenshots.
- `Sound/SESounds` plays what the shared `SESoundMixer` mixes.
- `App/SEMainWindow` is the settings window and the menu bar icon. There is no Dock icon.
- Taking a tool makes the app active, because only the active app may hide the pointer. Putting it away goes
  back to the app that was active before.
- Settings are in the defaults of `com.split-e.SEDesktopBugs`: `defaults read com.split-e.SEDesktopBugs`.

## Tried on macOS 26.6 with one Retina display

- Works: ants, all together, blood, rain and cracks over the real desktop; swinging the hammer; holding
  the drill; the wheel, the right button and Esc; clicks that go through without a tool and stay with
  one; Start, Stop and Quit; closing the window with the bugs out or not, and opening it again from the
  menu bar; starting with `--tray`; staying out of screenshots; starting at login, in the menu bar and with
  the saved settings; changing the resolution while it runs; ants without the recording permission, where
  the window says what is missing.
- Not tried by hand yet: how it sounds through speakers, Intel, macOS 13 to 15, a display that is not
  Retina, the other modes without the permission, the 3D tools live on the desktop.

## Limits

- Only the main display, the one with the menu bar.
- macOS shows its screen recording sign in the menu bar while the bugs are out.
- The app is not notarized, so on another Mac it has to be allowed by hand.

## Shared code

The commits before this folder's take Windows out of the shared code. The Windows version was built with
Visual Studio and run after that.
