# SuperCube35

A standalone digital-voice hotspot with no Raspberry Pi: a **Waveshare ESP32-S3-Touch-LCD-3.5** (3.5 inch capacitive touch screen)
drives a simplex **MMDVM_HS_Hat** radio modem over Wi-Fi. D-STAR, YSF/FCS, DMR, P25, NXDN and M17, one mode at a time, with a
caller map on the HOME screen and a browser page for full control. It is the 3.5 inch member of the SuperSpot family
(see also [SuperCube](https://github.com/lrizio/SuperCube) and [SuperSpotX](https://github.com/lrizio/SuperSpotX)).

Firmware source and guide: version 0.38.0 (NXDN callers are shown by callsign, from a list of about 21,000 IDs that the unit keeps up to
date). The ready-built firmware under Releases is still version 0.37.0; build from source for 0.38.0.

## What is here

| File | What it is |
|---|---|
| [`SuperCube35 User Guide.pdf`](SuperCube35%20User%20Guide.pdf) | every screen, the wiring, the caller map, your station settings, the browser page, battery and INA219 sensor, troubleshooting |
| `source/` | the firmware (PlatformIO project, env `cube35`) |
| [Releases](https://github.com/lrizio/SuperCube35/releases) | ready-built firmware v0.37.0: a full image and an app-only image |

## Wiring

| Waveshare 2.54 mm header | Modem (Raspberry Pi pin numbers) | What it is |
|---|---|---|
| pin 25 (GPIO44, TX) | pin 8 (the modem's RX) | data to the modem |
| pin 27 (GPIO43, RX) | pin 10 (the modem's TX) | data from the modem |
| pin 29 (GND) | pin 6 (GND) | ground |
| pin 31 (3V3) | pin 1 (3.3 V) | power for the modem (3.3 V only) |

Optional: an INA219 current sensor on the I2C pins (GPIO8 SDA, GPIO7 SCL, address 0x40) in the battery's + lead, for the power page.

## Install a ready-built firmware

From the [latest release](https://github.com/lrizio/SuperCube35/releases/latest), with Python and esptool (`python -m pip install esptool`):

```
python -m esptool --chip esp32s3 --port COMn write_flash 0x0 SuperCube35-v0.37.0-full.bin
```

The full image starts the unit with factory settings. To update a unit that already runs SuperCube35, write the app image at `0x10000`
instead, or upload it on the web page (System tab, Firmware update): your settings are kept.

## Build from source (Windows)

1. Install Python, then run `python -m pip install platformio`
2. Copy `source` to a short path, for example `C:\SuperCube35`
3. In `include`: copy `secrets.example.h` to `secrets.h` (needed to build; your Wi-Fi can also be added on the touch screen later).
   For DMR, copy `dmr_secrets.example.h` to `dmr_secrets.h` and fill in your network's server, port and hotspot password.
   Optional: `web_secrets.example.h` to `web_secrets.h`.
4. Plug in the board's USB-C and run `pio run -e cube35 -t upload --upload-port COMn`
5. Optional, for DMR callsigns: download `DMRIds.dat` (radioid.net) into `tools/data`, run `python tools/build_dmrdb.py`, then
   `python -m esptool --chip esp32s3 --port COMn write_flash 0x610000 tools/data/dmrdb.bin`

## First set-up

Join your Wi-Fi on the touch screen (WIFI tab), open `http://supercube35.local/` and on the **System** tab:
**enter your callsign, locator, position, DMR ID and ESSID** ("Your station" and the name card), and **change the web login**
(it starts as admin / admin). Until you save your callsign the unit identifies as `N0CALL`: **set it before you transmit.**
Then set your frequency (RADIO, FREQ) and link a reflector.

## Disclaimer

A personal project shared as it is, with **no warranty** of any kind. You use it at your own risk: that includes damage to
boards, modems, batteries or radios. Lithium batteries can catch fire if wired wrongly or short-circuited. You need an amateur
radio licence to transmit, and you are responsible for the frequency and mode you use. Reflector lists come from third-party
sources (the Pi-Star host files) and this project is not affiliated with them. Never publish your `secrets.h` or `dmr_secrets.h`.

## Licence

GNU GPL version 2 (see `LICENSE`). Parts derive from GPL code (G4KLX MMDVM, MMDVM_HS, P25 code by N2PLL). Map data: Natural Earth
(public domain); country prefixes: AD1C's country file (see `source/tools/data/cty_copyright.txt`).

73 de VK3EI
