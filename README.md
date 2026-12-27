# Doom for Mazda Connect

Runs the shareware version of Doom (episode 1) on the car's 800x480 screen, from the app list.

**Played on one car only:** Mazda 2 (2017), Mazda Connect 56.00.240B-ADR. That car already had MZD-AIO, and Doom was installed there over SSH. The USB installer was tested on a copy of the car's files, with and without MZD-AIO, but not yet from a real stick.

## Install

The car needs no other tweak.

1. Copy everything **inside** the `usb` folder to an empty FAT32 USB stick.
2. Park, start the car, plug in the stick and choose YES when the car asks.
3. Remove the stick when the screen says so. Doom is in the Applications list after the restart.

It installs on car software 55, 56, 58, 59 and 70 up to 70.00.335, and refuses others. Only 56.00.240B was tried in a car. Newer software may block scripts from USB sticks (reported from 59.00.502 on).

With SSH access, copy the `usb` folder to the car's `/tmp` and run `sh install.sh`, then `reboot`. The game takes about 11 MB.

If the car has no loader for extra apps, the installer adds the one from MZD-AIO. That changes `opera.ini`, and on 59 and 70 `systemApp.js`. It also turns off the screen's watchdog in `sm.conf`, as MZD-AIO does. Removing the last extra app puts these files back.

## Controls

| Action | Touch | Commander knob |
|---|---|---|
| Move, turn | Drag on the picture | Push |
| Fire, select | FIRE | Press |
| Open doors | USE, or a short tap | NAV button |
| Change gun | GUN | Turn |
| Menu | MENU | Back button |
| Leave | EXIT | HOME |

## Known limits

- There is an issue with sounds.
- The game closes when the car moves, but it cannot detect reverse gear. Close it before you reverse, because it might cover the backup camera.

## Remove it

Put an empty file named `UNINSTALL` on the same USB stick and plug it in, or run `sh install.sh remove`. This deletes saved games too.

## Building

`src/build.sh car doom-car` builds the program with Zig (`pip install ziglang`). `src/buttons.py` draws the touch buttons.

## Screenshots

<img width="1034" height="597" alt="image" src="https://github.com/user-attachments/assets/dcd4d85e-f364-4c23-9f0f-1872f9806fa3" />

<img width="1064" height="741" alt="image" src="https://github.com/user-attachments/assets/97f93cf3-743f-41d9-97c1-fea9a49216a6" />

<img width="1044" height="681" alt="image" src="https://github.com/user-attachments/assets/72ad2a70-5bcb-46ad-a32d-4b7c2e927fa7" />

<img width="800" height="450" alt="453296e6-8370-4467-8310-8d69385d9735" src="https://github.com/user-attachments/assets/7eb6f54f-ffcb-4fe3-afe6-fdf49b2a2848" />


## Credits and license
- Claude ai
- [doomgeneric](https://github.com/ozkl/doomgeneric) and [Chocolate Doom](https://github.com/chocolate-doom/chocolate-doom) (GPL-2.0), based on id Software's source code. The music chip emulator is Nuked OPL3 by Alexey Khokholov.
- `doom1.wad` is id Software's shareware file, version 1.9, unchanged. It is not under the GPL.
- [websocketd](https://github.com/joewalnes/websocketd) by Joe Walnes (BSD-2-Clause).
- `usb/loader` and the USB start method are from [MZD-AIO](https://github.com/Trevelopment/MZD-AIO) by Trevelopment and contributors (GPL-3.0). `cmu_dataretrieval.up` is the car maker's own diagnostic package; its license is unknown.

This project has no connection with Mazda or id Software.
