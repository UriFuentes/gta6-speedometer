# Speedometer for PengVIn

The native Linux port of this mod, built on PengVIn's mod SDK: the speed ring in the bottom
right corner of the minimap, the road speed limit sign that slides out near the limit, and the bar that turns pink
over it. It is a C++17 shared library, not the Windows `.asi`; the Visual Studio / CMake build in the repository
root does not build it.

Tested in game on the Xbox Series X build **1.0.2.1** with PengVIn 0.3.3, the **km/h with the speed limit sign**
build: the ring shows and tracks the car, and the road speed limit is read. `Simple`, `UpdateRate` and the margins
use the same settings file and were not checked separately. The other flag combinations were not driven in game
yet. The settings app on the in-game phone is **not** ported; use `speedometer.ini`.

## Build

You need a C++ compiler and PengVIn's `pengvin-mod` command (the `pengvin-mod` crate in the PengVIn repository).
From this folder:

    pengvin-mod build speedometer -- -std=c++20 -DSPEEDOMETER_KMH -DSPEEDOMETER_LIMIT_SIGN

The flags pick the version, as the five zips in the main README do:

| Flags | Units | Speed limit sign |
| --- | --- | --- |
| none | mph | no |
| `-DSPEEDOMETER_LIMIT_SIGN` | mph | yes |
| `-DSPEEDOMETER_KMH` | km/h | no |
| `-DSPEEDOMETER_KMH -DSPEEDOMETER_LIMIT_SIGN` | km/h | yes |

It writes `build/speedometer.so` (and `build/include/`, the SDK headers it was built with).

## Install

Copy `mod.toml` and `build/speedometer.so` into a folder named `speedometer` in your PengVIn mods folder, then
switch it on in the launcher's **Mods** tab (`speedometer = true` in `.pengvin/state.toml` also works). Start the
game and get in a car.

On the first run the mod creates `speedometer.ini` beside the library. It has the same settings as the Windows
versions (except `Units`, which the build flags fix): `LimitPopup` (`dynamic`, `always`, `off`; `1`/`0` from older
versions still work), `Simple`, `UpdateRate`, `MarginRight` and `MarginBottom`. Saving the file changes the
speedometer while you play.

If the ring does not show, open `.pengvin/logs/speedometer.log` in the mods folder. It says why.

## How it works

The same idea as the Windows mod: two hooks on the minimap tick (`0xB83EC0`) and the altimeter update
(`0xB84870`), call the game's own widget functions to add the ring's shape and its two texts to the minimap frame,
read the speed from the player-vehicle pointer and the limit from the road the game says you are on.

What changes is the plumbing: hooks, memory reads and the game-function calls go through PengVIn's host API, every
game function and callback is called with the title's Win64 calling convention (`__attribute__((ms_abi))`), and
the prologue check is done by the port before the host's chained detours are installed. The image is checked for
the 1.0.2.1 TimeDateStamp and SizeOfImage before any hook is touched, as in the Windows mod.

Not in the port yet: the settings app on the phone (upstream `src/phone`, seven more hooks) and the tests.
