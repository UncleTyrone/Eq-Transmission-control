![Eq's Transmission Control Mod: the rev counter gauge beside the minimap, in a Pfister Comet S2](media/banner.jpg)

# Manual Transmission (VISE plugin)

This tree is a local fork of Eq Transmission Control. It keeps the live Xbox
layout (**Y** shift up, **X** shift down, **RB** clutch, **DOWN** hands-off,
**B** gauge) and fixes the shift leaks that made Y exit the vehicle.

## Xbox shift hide (this fork)

On the Xbox land-vehicle layout, **Y is Exit Vehicle**, including hold and
double-tap. **X** is melee / door. The old 250 ms hold passthrough gave Y back
to the game, which exits the car.

**Choice:** while the player is seated, Y and X stay the plugin's until
release, in manual and in automatic. A short tap upshifts or downshifts. A
hold does not pass through and does not exit. A deliberate exit uses a
separate control: hold **DOWN** (hands-off), then press **Y**. Y+X together
still toggle manual/auto. L3+R3 is unused.

Y and X are also hidden while seated if `driving` drops (probe miss, gearbox
gap, detector hop). The player-car detector keeps the current car while that
gearbox is still updating, so traffic gearboxes cannot hop in and clear the
held gear. With two SDL controllers, the pad that is actually used owns the
filter; the other pad cannot steal it, and its Y is still hidden while seated
so it cannot exit the car. A busy second reader never gets a stale answer
that still has Y or X set.

Leaving a vehicle and getting back in starts manual in **1st**. The car does
not keep 5th from the last drive: reverse only works in first, so a parked
re-entry has to be first.

This fork's `config/ManualTransmission.ini` is the test copy (`log = true`).
Do not install it over the running game unless asked.

**[⬇ Download the latest release](https://github.com/MonolithBI/Eq-Transmission-control/releases/latest)**
(`ManualTransmission.asi` + `ManualTransmission.ini`; see [Install](#install))

A drop-in manual gearbox for GTA VI (Xbox Series build **1.0.2.1**) on PC runners, played with a controller, with a
rev counter on screen.

This is a port of **[Manual-6](https://github.com/jackonick/Manual-6) by jackonick**: the same idea, behaviour and
game research, rebuilt as a standalone plugin. Manual-6 is a *source mod* compiled into a VIctory-family runner; 

this is my attempt of both rewriting it so it works with Vodka, and turn it into just a drag & drop install. 
so now it's one `.asi` file you drop into **VISE**'s `plugins` folder, with no runner rebuild.

> **Status: early.** Tested on VODKA only, so far. LarpCity and CNF-Larp use the same input path and should work,
> but haven't been tried yet.

## What it does

Same as the Manual-6 mod, this one 'hijacks' the native gearing system of the game and gives you control over it.

By default the controls are **PC keys** (`input = keyboard`), meant to be put on spare buttons of your
controller (Steam Input, back paddles), so every controller button keeps its normal job:

| Key (in a car) | Does |
|---|---|
| **=** | Switch manual ⇄ automatic |
| **[** / **]** | Shift up / down (manual) |
| **- (hold)** | Clutch (manual) |
| **0** | Hide or show the gauge |

With `input = gamepad` they are on the controller instead:

| Button (controller, in a car) | Does |
|---|---|
| **X + B together** | Switch manual ⇄ automatic |
| **X (tap)** / **B (tap)** | Shift up / down (manual) |
| **LB (hold)** | Clutch (manual) |
| X / B (hold) | The game's own action, as normal |
| **Hold DPAD DOWN** | Every button is the game's again (the game's map and camera view) |
| **Hold DPAD DOWN, press B** | Hide or show the gauge; a "CAR GAUGE" row shows in that view |

Every key and button can be changed in the ini. I did my best to get hot reloading to work, as a result you should be able
to make changes to the .ini file while the game is running, and VICE should pick them up basically instantly. 
Somewhere in the future i'd like to move this to a nicer options menu, similar to the new LarpCity settings menu. 

**The gauge itself:** a rev counter beside the minimap with gear and road speed in kmh (can switch to mph in config) 
green gear number in manual, yellow with the clutch pressed inin, white in automatic mode. 
It should show only while you drive, and you can toggle it. 

## Requirements

- A runner VISE supports, such as **VODKA**, **LarpCity** or **CNF-Larp**
  ([VISE's list](https://github.com/letilav0/VISE#install-30-seconds)).
- **[VISE](https://github.com/letilav0/VISE/releases/latest)**, the latest release, installed beside the runner exe.
  This plugin follows VISE's newest version; older ones aren't supported. (as far as i am aware off, i didn't bother testing
  and tbh, since currently most runners and VISE are getting almost daily updates, just update your stuff dude.) 
- Game build 1.0.2.1. On any other build the plugin logs a warning and does nothing.
- For the gauge: `enable_overlay = true` in `vise.ini`. Without it the gearbox works and there is no gauge.

> **Known issue: VISE's overlay with the Steam overlay.** With both on, the game can hang on the loading screen
> (VISE's and Steam's `Present` hooks call each other). Until VISE has a fix, turn the Steam overlay off for the game,
> or leave `enable_overlay = false` and play without the gauge.
> (i fixed this bug in VISE myself, and will offer a PR to VISE soon after i clean that up...)

## Install

1. Download `ManualTransmission.asi` and `ManualTransmission.ini` from the
   [latest release](https://github.com/MonolithBI/Eq-Transmission-control/releases/latest).
2. Drag both files into VISE's `plugins\` folder, next to your runner (for VODKA: the folder holding `vodka.exe`).
3. Open `ManualTransmission.ini` and set any options you want (keys, buttons, kmh/mph, ...). Each one is explained there.
4. Start the game, get in a car and press **=** (or **X + B** with `input = gamepad`) to switch to manual.

On VODKA you can turn the plugin on and off in **Mods → VISE**.

Settings are in `ManualTransmission.ini`; each one is explained there. With `log = true` the plugin writes the
player's gearbox to `vise.log` twice a second, which helps with bug reports.

## Building

Needs Windows, Visual Studio 2022 (C++ desktop workload) and CMake 3.24+. The VISE SDK and MinHook are downloaded
at configure time.

```powershell
.\tools\doctor.ps1      # check tools, find runners and VISE
.\tools\build.ps1       # configure, build, run the unit tests
.\tools\deploy.ps1      # copy the plugin into your runner's VISE plugins folder
.\tools\package.ps1     # build a release zip into dist\
```

`src/core/` is pure C++20 and unit tested (`tests/`, doctest); `src/plugin/` is the Windows and VISE glue.

## License and credits

GPL-3.0-or-later, the same as Manual-6, whose design, game research and SPEC this project is based on.
See [CREDITS.md](CREDITS.md). No game files or game code are included.
portwatch-verify-9s0wttzjfg9k
