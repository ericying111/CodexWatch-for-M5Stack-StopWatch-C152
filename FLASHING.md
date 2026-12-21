# Flashing the M5Stack StopWatch C152

**Use this guide only for an M5Stack StopWatch C152 with an ESP32-S3 and 16 MB flash.** These steps assume a standard device with secure boot and flash encryption disabled. Before proceeding, check how to restore the factory software and save any data you need.

If your watch already runs the desired firmware, skip flashing and [pair it with the Windows app](README.md#1-pair-the-watch). Windows app updates require no changes to the watch.

## 1. Choose one image

Download **one** image and `SHA256SUMS.txt` from the [C152 firmware 2.2.2 page](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/tag/firmware-v2.2.2).

| File | Offset | Use |
| --- | --- | --- |
| `CodexWatch-C152.bin` | `0x0` | First install or full reinstall. **Replaces factory software and erases networks, pairings and sound settings.** |
| `CodexWatch-C152-app.bin` | `0x10000` | Update an existing Codex Watch installation with a matching partition layout and app0 active. Preserves settings in nonvolatile storage (NVS). |

This build uses `default_16MB.csv`. The partition table starts at `0x8000`, NVS spans `0x9000–0xdfff` and app0 starts at `0x10000` with size `0x640000`. Stop if you cannot confirm the layout and active slot for an app-only upgrade. Do not erase the entire flash.

## 2. Verify the download

Open PowerShell in the download folder. Compare the SHA-256 digest for the image with the entry for its exact filename. **Stop if the values differ.**

```powershell
Get-FileHash -Algorithm SHA256 -Path .\CodexWatch-C152*.bin
Get-Content .\SHA256SUMS.txt
```

## 3. Prepare the flashing tool and USB connection

The Windows app runs without Python. The flashing commands below use Python 3.12 and esptool 4.8.1. With Python 3.12 installed, run these commands in the same PowerShell window.

```powershell
python -m venv .flash-env
.\.flash-env\Scripts\python.exe -m pip install esptool==4.8.1
```

Choose **Quit** from the Codex Watch tray menu and close other serial tools. Connect the watch using a USB data cable. Identify its serial port in Windows Device Manager and replace `PORT` below with that port. Keep the watch powered during the write.

## 4. Run only the command for your chosen image

### Full installation

**This erases watch settings.** Use the full image for a first installation or a complete reinstall.

```powershell
.\.flash-env\Scripts\python.exe -m esptool --chip esp32s3 --port PORT write_flash 0x0 CodexWatch-C152.bin
```

### App-only upgrade

Use this command only if you confirmed the partition layout and app0 is active. It preserves watch settings.

```powershell
.\.flash-env\Scripts\python.exe -m esptool --chip esp32s3 --port PORT write_flash 0x10000 CodexWatch-C152-app.bin
```

## 5. Pair and connect

Wait for esptool to verify the write and reset the device. **Offline** is normal on first boot. Open the [Windows app](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/tag/v1.1.3) and follow the [pairing and network instructions](README.md#1-pair-the-watch).

## Build from source

To build your own images, run the commands below in the [firmware](firmware/) directory with Python 3.12. The first build downloads dependencies. The script builds and checks both images in `dist/` without writing to a device.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe build.py
```

If you edit `sounds.json`, run `build_sounds.py` before `build.py`. Leave the preset list in `src/presets.hpp` empty. Never distribute an image containing real pairing keys. Build paths can affect the ELF digest, so local hashes may differ from published files.

[Build details](firmware/README.md) · [Hardware specifications](https://docs.m5stack.com/en/core/StopWatch) · [esptool commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html)
