# Codex Watch firmware 2.2.2 for M5Stack StopWatch C152

Track Codex chats on the round display, switch between paired PCs and receive sound and vibration alerts over Wi-Fi. Use the [Windows app](../WINDOWS.md) to pair a computer. For ready-to-flash images and instructions, see the [flashing guide](../FLASHING.md).

![Running, Reply on PC and Done on the C152](../images/watch.svg)

This firmware targets the **M5Stack StopWatch C152** with an ESP32-S3, 16 MB of flash and OPI PSRAM. Confirm the hardware model before flashing. The PlatformIO configuration uses a generic board definition, and M5Unified detects the device at runtime. You can build and merge the images without connecting a watch.

## Display and standby

The green status LED turns off after startup. It may flash during reset or when entering download mode. The watch keeps listening over Wi-Fi when the display sleeps. Tap the screen or press a button to wake it. A new alert can also wake the screen.

After a prolonged Wi-Fi outage, the watch waits up to five minutes between connection attempts. Press a button or tap the screen to skip the wait. If only the selected PC goes offline, the watch stays on Wi-Fi and keeps looking for that PC.

On any **Offline** screen, hold yellow to open **Devices** or blue to open Wi-Fi setup. The ring fills in one second, counterclockwise for yellow and clockwise for blue. Release early to cancel.

## Build from source

Open PowerShell in this folder and use Python 3.12 to create a virtual environment.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe build.py
```

The first build downloads the toolchain and libraries. The script runs PlatformIO, checks the partition table, verifies the ESP32-S3 image digests and confirms that each segment appears at the correct offset. It writes both images and their matching `.sha256` files to `dist/`.

With the virtual environment active, run `python build.py` to repeat the build. To compile just the application, run `python -m platformio run -e stopwatch`. The resulting image is `.pio/build/stopwatch/firmware.bin`.

The source includes the local setup page, PCM audio and the sound generator. Only run `python build_sounds.py` if you change `sounds.json`. The watch uses eleven sounds. Starting a task is silent. The generator excludes the `Permission` cue from the firmware. All approvals take place on the PC.

### Toolchain

The published build uses PlatformIO 6.1.18, Espressif32 6.12.0, Arduino-ESP32 2.0.17, ESP-IDF 4.4.7 and Xtensa ESP32-S3 GCC 8.4.0 2021r2-patch5. PlatformIO generates images with esptool 4.9.0. The merge script uses esptool 4.8.1. See [platformio.ini](platformio.ini) for pinned versions and [third-party notices](THIRD_PARTY.md) for sources and licenses.

Keep the default relative `.pio/libdeps` directory. Absolute paths can appear in library assertions. Build locations also affect ELF debug information and its digest, so independent builds can produce different hashes.

Before sharing a build, check that `src/presets.hpp` contains only the empty sentinel and that the images contain no local paths or private settings. Keep personal configuration, flash dumps, `.pio`, ELF files and map files private.

## Choose one image

**A full installation replaces the factory software and clears watch settings.** Check how to restore the factory software and save any data you need. Use a trusted image and verify its SHA-256 before writing. These instructions assume secure boot and flash encryption are disabled.

| Installation | File | Offset | Effect |
| --- | --- | --- | --- |
| First installation or full reinstall | `CodexWatch-C152.bin` | `0x0` | Writes the bootloader, partition table, initial OTA data and app. Clears saved networks, pairings and sound preferences. |
| Existing Codex Watch installation with a matching layout and app0 active | `CodexWatch-C152-app.bin` | `0x10000` | Replaces only app0 and keeps settings in nonvolatile storage (NVS). |

**Never write the app-only image at `0x0`.** The full image covers the bootloader through the end of the app. It cannot serve as a backup of the entire 16 MB flash.

The `default_16MB.csv` layout places the partition table at `0x8000`, NVS at `0x9000–0xdfff`, initial OTA data at `0xe000` and app0 at `0x10000` with size `0x640000`. Stop before an app-only upgrade if you cannot confirm the layout and active partition. Do not erase the entire flash.

## Flash a local build

Connect the C152 with a USB data cable, identify its serial port and close any program using that port. Keep the watch powered throughout the write. Use the virtual environment above with esptool 4.8.1 and replace `PORT` with the actual port. **Run only the command for your chosen image.**

### Full installation — clears settings

```powershell
.\.venv\Scripts\python.exe -m esptool --chip esp32s3 --port PORT write_flash 0x0 dist/CodexWatch-C152.bin
```

### App-only upgrade — requires a matching layout and active app0

```powershell
.\.venv\Scripts\python.exe -m esptool --chip esp32s3 --port PORT write_flash 0x10000 dist/CodexWatch-C152-app.bin
```

## Pair the watch and connect to Wi-Fi

1. Run the Windows client and connect the watch over USB. Connect only one ESP32 device at a time. If the watch displays a setup QR code, press either physical button briefly to return to the watch face.
2. Confirm the computer name, select **Pair Device** and wait for the watch to restart and verify the pairing. Use 1–20 printable ASCII characters without leading or trailing spaces. Each PC has its own key. The first PC becomes the default.
3. Connect the watch to a password-protected **2.4 GHz** network that can reach the PC. If you already saved a working network, let the watch reconnect. Saving a network stores the credentials. The watch comes online after joining the network and receiving a verified reply from the PC.
4. Leave the Windows client running and check **Status** for **Online**. Once connected, you can unplug USB. Stopping the listener takes the watch offline.

### Set up Wi-Fi from Windows

Keep USB connected. After the pairing check succeeds, go to **Settings → Watch Wi-Fi**, select **Scan**, choose the network, enter its password and select **Save Wi-Fi**. The PC needs a private IPv4 address and can use Ethernet. If the names differ, confirm the pairing again.

### Set up Wi-Fi from a phone

Hold the blue button for one second. Scan **Join Wi-Fi** to connect to `StopWatch_01`. Stay connected if the phone reports no internet. Once the watch assigns an address, scan **Open Setup** to open the local HTTP page. Find or add a network, save it and tap **Done**.

The hotspot generates a fresh password for each session, accepts one phone and shuts down after five minutes without activity. You can configure Wi-Fi before pairing a PC. Adding a PC also requires its unique key, so USB pairing is the simplest option.

### Network and device limits

The watch remembers up to 10 personal Wi-Fi networks and 10 PCs. Network names use 1–32 UTF-8 bytes and passwords use 8–63 bytes. Networks with the same name share one record.

Keep the PC and watch on the same trusted subnet. The listener needs local IPv4 broadcasts and UDP port `18765`. Guest networks, wireless client isolation and firewall rules can prevent discovery even after Wi-Fi connects. The desktop client also needs access to local Codex sessions.

## Follow chats and switch PCs

Pair each new PC separately. The watch follows one PC at a time and keeps your selection when you add another PC. Hold the yellow button for one second, swipe through **Devices** and tap an online PC. The switch takes effect after verification. If the selected PC goes offline or is removed, the watch waits for your next choice.

With a CW3 client, you can follow up to 16 main chats. Press yellow to go back one chat or blue to go forward. You can also swipe in either direction. Tap the watch face to switch between weekly and five-hour usage limits.

CW3 uses authenticated encryption for chat states and rendered titles. Legacy CW2 sends a single authenticated status without encryption. Use a trusted network, protect physical access to the watch and its USB port, and handle replies and approvals on the PC.
