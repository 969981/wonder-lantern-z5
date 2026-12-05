# Z5 Extensions

> [!CAUTION]
> ## ⚠️ Read before going back to stock (updated 2026-12-05)
>
> **Go back to stock with `EG165050.BIN` from the installer's "restore-stock-MAIN" folder. Do not use Nikon's full package `Z_5_0150.bin`.**
>
> - **Why:** this project changes only MAIN. The stock-MAIN-only file rewrites only MAIN and leaves the EX sub-processor and everything else alone. Tested on the author's camera: going back to stock with it, then installing the extension firmware again, both worked.
> - **What the full package does:** besides MAIN it re-flashes the **EX sub-processor, the body VR (stabiliser) and the touch panel**. All of this happens while the progress bar shows **the first cell**, which can last a long time. **If the battery is removed then, the camera may not turn on at all and cannot be repaired by software; only opening the camera or Nikon service can fix it.**
> - **It has happened:** a user went back to stock with the full package, it **stayed in the first cell for about 20 minutes**, the battery was removed, and the camera no longer works.
> - **Before updating:** charge the battery fully. **Remove third-party lenses**; fit a Nikon lens or the body cap. Keep only one firmware file on the card.
> - **During the update:** do not turn the camera off, remove the battery or card, or press buttons. If the progress stops for a long time, **keep waiting**, photograph the screen and contact the maintainer; **do not remove the battery**.
> - **Lens compatibility:** tested only with **Nikon, Tamron and Viltrox** lenses. Other third-party lenses (especially other Chinese brands) are **not guaranteed** to work. One report so far: a Yongnuo 85 mm lens is not recognised with this firmware (aperture ring not detected, lens not activated); under investigation.
> - **Rescue limits:** the SAPP rescue can repair MAIN only. It cannot help when EX is damaged.
>
> Full steps: [Going back to stock](#going-back-to-stock-use-the-stock-main-file-not-nikons-full-package).

> The current release is **B52** (firmware B47 + card module B52, tested on the author's camera): adds a film date stamp and groups the Extensions menu.
>
> **Rescue (SAPP).** A broken MAIN firmware can be repaired without opening the camera; the principles and method are documented in [WonderLantern/z5-sapp-rescue](https://github.com/WonderLantern/z5-sapp-rescue). That repository now holds documentation only: the rescue programs have been withdrawn, because their rear-LCD part used data copied from the stock firmware and was not a clean-room implementation.

[中文](README.md)

Feature extensions for the Nikon Z 5, firmware C 1.50. **This repository contains no Nikon firmware.** You supply the official update file, and `patch.py` verifies it and builds the update on your own computer.

This project is not affiliated with, authorised by, or supported by Nikon. **Flashing modified firmware can damage your camera. Use it at your own risk.** So far it has been tested on only one camera, the author's.

## Features

| Feature | Description | Camera tested |
| --- | --- | --- |
| Custom shutter sound | Plays a WAV from the card, up to 5 sounds, with sound and volume settings and separate switches for electronic and mechanical shutter (mechanical off by default) | **Tested on the author's camera** (A55) |
| English / Chinese menus | Every menu of the card module has English and Simplified Chinese text and follows the camera language automatically: Simplified Chinese when the camera is set to Simplified or Traditional Chinese, English for every other language | Chinese: in use on the author's camera. English: checked in the emulator (except the Photo aspect page), no separate camera record |
| Histogram with level | Shows the histogram on the virtual horizon page | Yes (photo mode, rear monitor) |
| Framing grid styles | Adds 3×3 and 2×2 to Custom Setting d8. The stock "On" remains 4×4 | Yes (photo mode, rear monitor) |
| Photo highlight display (zebra) | Brings the stock movie highlight display to photo live view, with its own switch in the Setup menu | Yes (photo mode, rear monitor) |
| Standby wake fix | Keeps the features when the camera wakes immediately after the display turns off | Yes |
| Portrait UI (test) | Shooting display, i menu and setting pages turn upright when the camera is held vertically | Author's camera, still in testing |
| Portrait touch (test) | Touch follows the portrait layout, including strip dragging; can be turned off | Author: "mostly usable" |
| Focal length | Shown for every CPU lens (stock: power-zoom lenses only); can be turned off | Yes |
| Battery percent | Remaining charge shown in the battery icon; can be turned off. From B19 the digits and % use Noto Sans glyphs instead of the blocky digits | Yes (font: B19/B20 on camera) |
| Extensions menu | All switches in one row, "Extensions", at the end of the Setup menu; since B51 grouped into Portrait, Display and Film | Yes (B52) |
| Custom DISP | Per-page level, histogram and details with separate LCD and EVF page memory | User reported A39 worked; A52 tested on the author's camera |
| Timed Bulb | Set hours, minutes, seconds, shot count and interval in the photo shooting menu. Start exits the menu and begins exposure about 1.5 seconds later. How it works and the measured data: [docs/TIMED_BULB.md](docs/TIMED_BULB.md) (Chinese) | **Tested on the author's camera** (series: A55) |
| Photo aspect | 4:3, 5:4 or 2.33:1 in the photo shooting menu; JPG and NEF are recorded in that shape. **From B18 the live view is cropped natively by the camera**: the monitor and the viewfinder show the stock black frame, the picture is not distorted, there is no software mask any more and Custom DISP is not needed; the change applies by itself after leaving the menu and at power-on. NEF-only shots also play back and zoom in the chosen shape. **Known issues:** with NEF only, the first zoom in the instant review is sometimes black or garbled; at 2.33:1 the small navigator window in zoomed playback is slightly distorted. See [docs/PHOTO_ASPECT.md](docs/PHOTO_ASPECT.md) (Chinese) | **Tested on the author's camera** (B18) |
| Film grain FILM | FUJI400 / HP5, strength 1–6, on the JPG and the NEF's embedded preview; about 1.1 s per image. **Avoid high-speed bursts with grain on** (low-speed 3 fps ran 20+ frames without waiting; high speed waits 1–2 s after 4 frames). Implementation and parameters: [docs/FILM_GRAIN.md](docs/FILM_GRAIN.md) (Chinese) | **Tested on the author's camera** (A52) |
| Film date stamp | Setup menu -> Extensions -> Film features -> Film date stamp: prints the shooting date in the lower right of JPEGs (upright, following the photo orientation). 5 formats (Y-M-D, Y-M-D h:m, M-D-Y, D-M-Y, D h:m), 4 colours (orange, red, yellow, white), optional glow; off by default. The JPEG of RAW+JPEG and the full-screen playback preview carry it too, for every photo aspect (4:3, 5:4, 2.33:1, ...); NEF raw data is unchanged. Settings live on the card in `SHUTTER\Z5STAMP.CFG` | **Tested on the author's camera** (B52) |
| Lightroom grain inside the NEF | With "NEF write: On" the camera writes matching Lightroom grain into the NEF's own XMP; with Lightroom's raw default set to "Camera Settings" it applies on import, no sidecar files | **Tested on the author's camera** (Lightroom Classic 13.2) |
| Faster photo listing over USB | Speeds up listing photos on a computer over USB (port of Z30 mtp-fast); on whenever the card module is installed | Ran on the author's camera, **effect not verified** |
| Test records | One-press record of a problem (`Z5LOG` folder) for feedback | Yes |
| Loading with two / slow cards | The features now load with two cards, slow cards or quick power cycles (before, a boot past 6 s gave up and My Menu showed `X3 A1`); the boot loader now retries every 100 ms up to 40 times, so the features appear sooner with two cards | **Tested on the author's camera** (B46 module + B47 firmware) |
| USB direct link (experimental) | The firmware adds PTP vendor operations 0x9FF0..0x9FF7: over USB a computer can read allow-listed camera memory ranges and read/write card files such as `Z5APP.BIN` (the author uses it to update the module without removing the card). No computer-side tool ships with this release; see [docs/PTP_USB.md](docs/PTP_USB.md) (Chinese) | **Tested on the author's camera** (B45/B47) |
| Burst speed-up (test) | Mechanical 233 → ~195 ms/frame (camera-tested with FX and DX lenses). **Silent: no clear gain yet** (~380 ms/frame vs 400 stock; under investigation). **AF-S only: in AF-C focus also stays at the first frame, not for tracking.** Setup menu row "连拍提速" below the extension row, two switches (mechanical / electronic; from A50 off at every power-on, turning them on lasts until power-off). While on, "view all in continuous mode" cannot show live view during a burst. See [docs/BURST_SPEED.md](docs/BURST_SPEED.md) (Chinese) | Older upstream build: mechanical tested, silent ineffective; this combination awaits camera testing |

The new features have not been checked separately in the viewfinder or in movie mode, and restoring stock behaviour by removing the card has not been rechecked on the latest build. See [PLAN.md](PLAN.md) for completed and future work and [docs/PROGRESS.md](docs/PROGRESS.md) for development notes (both in Chinese).

**Current version B52** (firmware B47 + card module B52, tested on the author's camera): adds the film date stamp (see the table). B50 added the stamp, B51 grouped the Extensions menu and added the date page, B52 stamps the RAW+JPEG and full-screen playback previews for every photo aspect and moves the settings file into the `SHUTTER` folder (an old `Z5STAMP.CFG` in the card root is still read). The card module was tested on the author's camera with B49 firmware; B49 only adds the author's USB read operations to B47, and the module uses nothing that differs. The B50 standby fix (#14) is included and still not separately confirmed.

**B50** (firmware B47 + card module B50): It fixes [#14](https://github.com/WonderLantern/wonder-lantern-z5/issues/14) on top of B47: with Portrait UI on, the screen dimmed, woke up again and never went to standby. The portrait wake repaint presses the shutter halfway for a moment and took the dimming before standby for a wake; B50 now waits for a real half-press after a pause before it repaints. This should fix it in theory; please test and report. Until it is confirmed, turning Portrait UI off also avoids the problem.

**B47** (firmware B47 + card module B46, the combination tested on the author's camera): on top of B18 it fixes the features not loading with two cards, slow cards or quick power cycles (`X3 A1`) and retries the boot load faster; the battery percent uses clearer digits; changing the shutter-sound type or volume no longer reads freed memory (B20); 1.WAV is read in the background at power-on so slow cards no longer hang the boot (B27); the firmware adds experimental USB direct-link operations (see the table).

**B18**: photo aspect now uses native live view (4:3, 2.33:1 and the new 5:4). The camera's own live-view pipeline crops the picture and the camera draws the black frame, so **the old software mask's empty boxes after a shot and its flicker are gone**. 5:4 uses the 5:4 preview sizes and black frame that Nikon left in the stock firmware. The full story of how the mask problem was solved is in [docs/PHOTO_ASPECT.md](docs/PHOTO_ASPECT.md) (Chinese). Since A91 NEF files keep the stock RAW size (Lightroom opens them) and the installer needs no Python and comes in English; since A81: Bulb series with shot count and interval, separate electronic/mechanical shutter-sound switches and menus that follow the camera language. Tested on the author's camera (the USB listing speed-up's effect is still not verified; live view over HDMI not tested).

**Known photo-aspect issues** (the recorded photo is not affected): with NEF only, the first zoom in the instant review is sometimes black or garbled (pressing zoom again works); at 2.33:1 the small navigator window in zoomed playback is slightly distorted; playback zoom works only for photos in the currently selected aspect. See [docs/PHOTO_ASPECT.md](docs/PHOTO_ASPECT.md) (Chinese). Please avoid high-speed bursts with film grain on.

**A39** combines the A19 timed Bulb menu with Custom DISP from PR #6. Enable Custom DISP under Setup Menu → Extensions → Custom DISP. Each of the four pages has its own level, histogram and detail settings. The LCD keeps a display-off position, and the EVF cycles the four visible pages.

The user reported that A39 worked in camera testing. Individual display scenarios and video were not reported separately. See the [portrait notes](docs/PORTRAIT_UI.md) and [Custom DISP handoff](docs/CUSTOM_DISP_HANDOFF.md).

## Windows tool (no installation)

Download `Z5Extensions-EN.exe` (English) or `Z5Extensions.exe` (Chinese) from the [B52 release (updated 2026-12-05: adds the stock MAIN restore file)](https://github.com/WonderLantern/wonder-lantern-z5/releases/tag/b52-restore-20261205). It generates the B47 firmware and the B52 card module and card files from the official C 1.50 file. It is a standalone Windows program: Python does not need to be installed. These two programs are the only downloads: separate module files and update bundles are no longer provided. To update, download the new exe. The English program writes English instructions and an English shutter sound converter into the output. If the decoder download fails (for example behind a GitHub accelerator, a proxy or antivirus HTTPS scanning), the program shows a link: download the decoder archive in a browser and choose it in the program; every file is still checked against its fixed SHA-256.

## Usage

**B47 needs new firmware** (boot-load retry and USB direct-link operations). Coming from any older version, including the B18 firmware (SHA-256 starting `b1f8cdc9`), flash it once as below and replace Z5APP.BIN on the card as well. Back up Z5APP.BIN and SHUTTER/MENU.DAT first; keep your MENU.DAT to keep your settings.

### 1. Prepare

- Python 3.10 or newer.
- The Z 5 C 1.50 update `Z_5_0150.bin` from Nikon's website, with SHA-256
  `efc0ce70dcafdd96c64e95d8d50f6b7f0509fc0c2840b28d12b6f9e4877ee776`.

### 2. Build

Download this repository and run this in its folder:

```bash
python patch.py --source Z_5_0150.bin --output output
```

The first run needs an internet connection: the tool downloads a fixed version of the decoder files from [z5mod](https://github.com/youyli03/z5mod) and checks their hashes. Nothing is written unless the result matches the release manifest byte for byte. Output:

```text
output/EG165050.BIN              firmware update
output/card/Z5APP.BIN            card module
output/card/SHUTTER/MENU.DAT     settings file, must stay on the card
output/card/SHUTTER/1-5.WAV      default test sounds (five)
output/card/Z5LOG/DIAG01-20.BIN  20 empty test-record files
```

The SHA-256 of `EG165050.BIN` should be `86b43103b24c3df9c43bfc73e46d0ee483c91adf48197c504fb3457220721852` (B18 firmware + USB direct-link operations + boot-load retry 100 ms x 40); `card/Z5APP.BIN` should be `a965f49477d8aaed2e7d62657961bd6391e1aa823d403b55cd85bbd6ca5f4d61` (B52). Do not redistribute this file.

### 3. Flash (once)

1. With a well-charged battery, put only `EG165050.BIN` in the root of the card.
2. Go to Setup menu → Firmware version → Update and follow the on-screen prompts.
3. Turn the camera off, remove the battery for a moment, and put it back.
4. Delete `EG165050.BIN` from the card.

### 4. Memory card

Copy the contents of `output/card/` to the root of the card. Five test sounds are included, and you can replace them with your own:

```text
A:\Z5APP.BIN
A:\SHUTTER\MENU.DAT
A:\SHUTTER\1.WAV ... 5.WAV
A:\Z5LOG\DIAG01.BIN ... DIAG20.BIN
```

Files created by the camera do not persist, so `MENU.DAT` and the 20 record files in `Z5LOG` must already be on the card.

### 5. Sound format

Custom sounds must be named `1.WAV` to `5.WAV`, and you do not need all five. Use a WAV with a standard 44-byte header: uncompressed PCM, 48 kHz, 16-bit, stereo, at least 2000 bytes. Up to about 1.28 seconds is read. The sound should start at the very beginning of the file, because leading silence makes the shutter sound late.

To convert a file (requires Python 3):

```bash
python tools/make_snd_wav.py your_sound.wav --out converted
```

The result is `SND.WAV` in that folder. Rename it and put it in `SHUTTER`.

### 6. Menus

The card module's settings are in the **last three rows of the Setup menu**:

| Setup menu row | What it does |
| --- | --- |
| Extensions | Switches for every feature, grouped since B51 (see below) |
| Burst speed-up | Two switches: mechanical shutter speed-up and electronic shutter speed-up. Off at every power-on; when turned on it lasts until power-off. With it on, the stock "show all frames in a burst" cannot show live view during the burst, and exposure and focus stay at the first frame, so use it with AF-S only. See [docs/BURST_SPEED.md](docs/BURST_SPEED.md) |
| Save log | When something goes wrong, stay on that screen, come here and press OK to save a record. The row shows its number ("01"); after all 20 fill, the oldest is overwritten |

**Extensions** (B52):

```
Extensions
├─ Shutter sound        separate electronic / mechanical switches; type, volume; Reload re-reads the sound files
├─ Portrait features
│   ├─ Portrait UI      On/Off: portrait layout master switch (on in the generated settings file)
│   └─ Portrait touch   On/Off: when off, touches in portrait are ignored; landscape is unaffected
├─ Display features
│   ├─ Photo zebra      On/Off: also turn on the stock highlight display pattern in Custom Settings group g
│   ├─ Focal length     On/Off: focal length for every CPU lens
│   └─ Battery %        On/Off: charge in percent inside the battery icon, red at 20 % and below
├─ Film features
│   ├─ FILM             Off / FUJI400 / HP5; Strength 1-6; NEF write (on: Lightroom grain in the NEF)
│   └─ Film date stamp
│       ├─ Date stamp   On/Off (off by default)
│       ├─ Format       Year Month Day / Year Month Day Time / Month Day Year / Day Month Year / Day Time
│       ├─ Color        Orange / Red / Yellow / White
│       └─ Glow         On/Off
└─ Custom DISP          one master for DISP0-DISP3; level, histogram and details per page; LCD/EVF remember their pages separately
```

- **Back** returns one level up; from a group page it returns to Extensions.
- Film grain: see [docs/FILM_GRAIN.md](docs/FILM_GRAIN.md). The date stamp is printed in the lower right of JPEGs, upright for the photo orientation. The JPEG of RAW+JPEG and the full-screen playback preview carry it too. NEF raw data is unchanged.
- **Where the date stamp settings are saved.** A change is written at once to `SHUTTER\Z5STAMP.CFG` on the card and read back.
  - If the write fails, "!" appears after the Date stamp row and the change is not applied.
  - An old `Z5STAMP.CFG` in the card root (B50/B51) is still read. Change any date setting once in the camera and it is saved in the new place; after that the old file can be deleted.
  - Other settings are kept in `SHUTTER\MENU.DAT`.
- **Upgrading from B50 or earlier.** Every switch keeps its state; it has only moved into a group.

Other:

- **Framing grid:** Custom Setting d8, with On (4×4), Off, 3×3, or 2×2 (centre cross).
- **Histogram with level:** press DISP to reach the virtual horizon page. It appears about 1 second after power-on or wake, and "Apply settings to live view" must be on.
- **Status:** the last row of MY MENU shows the module status. `OK ...` means it is working (`正常 ...` in Chinese).

Select **Extensions → Custom DISP → DISP0..DISP3 → Level → Native** for the L37 experiment. Native pose/setup is active again; visiting the stock level page first is no longer required. L37 addresses a suspected stale-dirty callback during LCD/EVF switching, but the L30 hard hang is not confirmed fixed on hardware. TypeA remains available.

With the master on, DISP cycles logical pages while the native page stays DISP0. Details on uses original DISP0 masks; details off projects DISP1 masks onto DISP0, preserving basics and battery. Accepted page changes save logical LCD/EVF identities to the existing settings file, and startup restores them after a valid read. Turning the master off restores native page selection. All logical pages use the existing scoped native-level or TypeA path and private cached histogram. The complete combination still needs camera validation.

### 7. Reporting a problem

Stay on the screen where the problem shows, take a photo of it, then use Extensions → Save log and note the number with a sentence on what you did. Send the written DIAG files from `Z5LOG`, the photos and the notes. The records hold only UI drawing, touch and battery state, no image content.

## Recovery

If the camera freezes, the power switch and removing the card may have no effect:

1. Remove the battery.
2. Remove the card, or delete `Z5APP.BIN` from it on a computer.
3. Put the battery back and turn the camera on. Without the module, it runs the stock path.

### Going back to stock (use the stock MAIN file, not Nikon's full package)

The installer's result folder contains "restore-stock-MAIN" (also written by `patch.py` as `restore-stock-MAIN/`). Its `EG165050.BIN` is the stock C 1.50 MAIN taken unchanged from your own `Z_5_0150.bin` (SHA-256 `1d9742a9…e98`). **Tested on the author's camera:** installing it from the camera's firmware update menu went back to stock, and installing the extension firmware again worked (2026-12-05).

1. Charge the battery fully. Remove third-party lenses; fit a Nikon lens or the body cap.
2. Copy only this `EG165050.BIN` to the root of the card in slot 1. Do not also keep this project's `EG165050.BIN` or a `Z_5_*.BIN` on the card. Delete `Z5APP.BIN`.
3. Setup menu → Firmware version → Update.
4. During the update do not turn the camera off or remove the battery or the card. If the progress stops for a long time, keep waiting, photograph the screen and contact the maintainer; **do not remove the battery**.

**Do not use Nikon's full `Z_5_0150.bin` to go back.** This project changes only MAIN; the EX sub-processor was never changed and does not need to be written again. The full package re-flashes EX, and if power is lost or the battery is removed during that part, the camera may not turn on at all and cannot be repaired by software (offline analysis, `camera_verified: false`).

## Repository contents

| Path | Contents |
| --- | --- |
| `patch.py`, `patch_data/` | Build tool and patch data: addresses, short original-byte fragments for verification, and this project's code |
| `card/Z5APP.BIN` | Prebuilt card module, containing only code from this project and the z5mod SDK |
| `card/SHUTTER/` | Default test sounds |
| `src/` | Source for the card module and firmware hooks |
| `tools/` | Audio converter |
| `PLAN.md` | Completed and future work (Chinese) |
| `docs/` | Film grain implementation, development notes, custom DISP handoff and module build instructions (Chinese) |
| `tests/card_module/` | Host tests for visibility, settings (including FILM), refresh intervals and the shared histogram raster |

The [module build instructions](docs/CARD_MODULE_BUILD.md) describe the pinned SDK and private MAIN inputs. Most users only need `patch.py` or the prebuilt module.

## Credits and licence

This project's code is released under the MIT licence. See [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).

This project builds on the following work. Thanks to their authors and contributors:

| Project | How it was used |
| --- | --- |
| [z5mod](https://github.com/youyli03/z5mod) | Used directly: card module loader, SDK and firmware decoder |
| [wonder-lantern-z30](https://github.com/WonderLantern/wonder-lantern-z30) | Approach studied: histogram with level, grid parameters, photo zebra, and the bring-your-own-firmware release model. Its code is not copied; the Z 5 addresses and hooks were located and written separately |
| [WonderLantern-z6](https://github.com/WonderLantern/WonderLantern-z6) | Feature design studied: custom shutter sounds and framing guides |
| [z7-qemu](https://github.com/WonderLantern/z7-qemu) (by [R3tr0ooo](https://github.com/R3tr0ooo)), [z6-qemu](https://github.com/WonderLantern/z6-qemu) | Our emulator, [z5-qemu](https://github.com/WonderLantern/z5-qemu), derives from these and was used to check menus and buttons |
| [z7ii-qemu](https://github.com/nightglasses/z7ii-qemu) | Reference for the emulator's live view and autofocus plans |

The default test sounds are provided by the maintainer. See [NOTICE.md](NOTICE.md).
