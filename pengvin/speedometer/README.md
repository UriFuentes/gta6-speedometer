# Speedometer for PengVIn

The native Linux port of this mod, built on PengVIn's mod SDK: the speed ring in the bottom right corner of the
minimap, the road speed limit sign that slides out near the limit, the bar that turns pink over it, and the
settings app on the in-game phone. It is a C++20 shared library, not the Windows `.asi`; the Visual Studio / CMake
build in the repository root does not build it.

Tested in game on the Xbox Series X build **1.0.2.1** with PengVIn 0.3.3: the km/h with the speed limit sign
build showed the ring tracking the car and reading the road limit, and the phone build's **Speedometer** app on
the in-game phone was opened and its settings changed and saved. `Simple`, `UpdateRate` and the margins use the
same settings file and were not checked separately, and the other flag combinations were not driven in game yet.

## Build

You need a C++ compiler and PengVIn's `pengvin-mod` command (the `pengvin-mod` crate in the PengVIn repository).
From this folder:

    pengvin-mod build speedometer -- -std=c++20 -DSPEEDOMETER_KMH -DSPEEDOMETER_LIMIT_SIGN

The flags pick the version, as the five zips in the main README do:

| Flags | Units | Speed limit sign | Settings app on the phone |
| --- | --- | --- | --- |
| none | mph | no | no |
| `-DSPEEDOMETER_LIMIT_SIGN` | mph | yes | no |
| `-DSPEEDOMETER_KMH` | km/h | no | no |
| `-DSPEEDOMETER_KMH -DSPEEDOMETER_LIMIT_SIGN` | km/h | yes | no |
| `-DSPEEDOMETER_PHONE` | mph or km/h, you switch | yes, you can turn it off | yes |

It writes `build/speedometer.so` (and `build/include/`, the SDK headers it was built with).

## Install

Copy `mod.toml` and `build/speedometer.so` into a folder named `speedometer` in your PengVIn mods folder, then
switch it on in the launcher's **Mods** tab (`speedometer = true` in `.pengvin/state.toml` also works). Start the
game and get in a car.

On the first run the mod creates `speedometer.ini` beside the library. It has the same settings as the Windows
versions: `Units` (phone build only; the other builds keep their own), `LimitPopup` (`dynamic`, `always`, `off`;
`1`/`0` from older versions still work), `Simple`, `UpdateRate`, `MarginRight` and `MarginBottom`. Saving the file
changes the speedometer while you play.

`mod.toml` declares `abi = "1.7"`: the phone app API arrived in that version of the mod interface.

If the ring does not show, open `.pengvin/logs/speedometer.log` in the mods folder. It says why.

## The settings app on the phone

Only in the `-DSPEEDOMETER_PHONE` build, the same page as `SpeedometerPhone` upstream: open the phone, choose
**Speedometer** on the home screen, and set units, speed limit visibility, the simplified speedometer and the
update rate. Changes apply at once and are saved to `speedometer.ini`; moving the focus with the arrows, Accept
(Enter, Space, A, left click) and Back (Esc, Backspace, B, right click) work as on the phone itself. Switching the
update rate back to Instant from 1 s or 2 s asks first (the battery drain dialog).

## How it works

The same idea as the Windows mod: two hooks on the minimap tick (`0xB83EC0`) and the altimeter update
(`0xB84870`), call the game's own widget functions to add the ring's shape and its two texts to the minimap frame,
read the speed from the player-vehicle pointer and the limit from the road the game says you are on.

What changes is the plumbing: hooks, memory reads and the game-function calls go through PengVIn's host API, every
game function and callback is called with the title's Win64 calling convention (`__attribute__((ms_abi))`), and
the prologue check is done by the port before the host's chained detours are installed. The image is checked for
the 1.0.2.1 TimeDateStamp and SizeOfImage before any hook is touched, as in the Windows mod.

The phone app is the one part that is not a like-for-like port. Upstream adds its page with seven more hooks into
the game's phone; PengVIn has a phone-app API instead (ABI v1.7): an app is a tile on the phone's home screen
that paints 512 x 1024 RGBA pixels and gets the presses. The port reuses upstream's `PhoneApp` state machine, its
vector drawings (`app_drawing`) and its outline font, and adds a small software renderer (`phone/raster.cpp`)
that paints those drawings into the phone's pixels — so no new game hooks, and the page looks the same. Two small
differences: the preview's limit sign is drawn out or in without the eased slide, and the app stays upright (it
does not turn with the phone).

Not in the port yet: the tests (upstream's Windows test suite is unchanged).
