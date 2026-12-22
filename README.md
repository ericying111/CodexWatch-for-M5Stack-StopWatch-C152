# Codex Watch for M5Stack StopWatch C152

| Compatibility | Requirements |
| --- | --- |
| Watch | **[M5Stack StopWatch C152](https://docs.m5stack.com/en/core/StopWatch)** with ESP32-S3, 16 MB flash and a 466 × 466 display |
| PC | **Windows 10 or 11, x64**, with access to local Codex desktop sessions. No Python installation is required. |
| Setup | A USB-C data cable for flashing and pairing |
| Network | Password-protected **2.4 GHz Wi-Fi** for the watch. Connect the PC to the same local network over Ethernet or Wi-Fi. |

## What it does

Step away from your desk and see which Codex chat is still running, which needs your reply and which just finished. The Windows app sends status updates directly to your watch over your local network.

![Three watch faces showing Running, Reply on PC and Done](images/watch.svg)

| Feature | How it works |
| --- | --- |
| Multiple chats | Follow up to **16** main chats. Each has its own title and timer. Alerts still arrive when you’re looking at another chat. |
| Sound and vibration | Tasks start silently. With vibration on, you’ll feel two pulses when Codex needs a reply, one when a task finishes and three on an error. Answer questions and approve requests on the PC. |
| Usage limits | Tap to switch between weekly and five-hour usage limits when available. The inner ring shows how much remains and turns orange at 10% or below. |
| Multiple PCs | The watch remembers up to 10 PCs and 10 networks. It follows one selected PC at a time. |

## Downloads

> **A full flash replaces the factory software and erases Wi-Fi networks, pairings and sound settings.** Read the [flashing guide](FLASHING.md) before choosing an image. Updating the Windows app leaves the watch untouched.

| Package | When to use it |
| --- | --- |
| **[Download the Windows x64 installer · 1.1.4](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/v1.1.4/CodexWatch-1.1.4-win-x64.exe)** | For first-time setup and upgrades. [Installation guide](WINDOWS.md#install-codex-watch) · [Checksums](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/v1.1.4/SHA256SUMS.txt) |
| **[C152 · 2.2.2 · Full image](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/firmware-v2.2.2/CodexWatch-C152.bin)** | First installation or full reinstall at `0x0`. |
| **[C152 · 2.2.2 · App only](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/firmware-v2.2.2/CodexWatch-C152-app.bin)** | Upgrade at `0x10000` only after confirming a matching partition layout with app0 active. |
| [Firmware source](firmware/) · [ZIP](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/firmware-v2.2.2/CodexWatch-C152-2.2.2-source.zip) | Includes the local setup page, sounds and build scripts. |

[Windows app](WINDOWS.md) · [Watch firmware](firmware/README.md) · [Flashing and verification](FLASHING.md) · [Latest Windows update](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/latest)

## 1. Pair the watch

Run the installer and choose a folder. You can add a desktop shortcut and choose whether Codex Watch starts when you sign in. Select **Install** or **Update Now**, then **Open Codex Watch**.

If this is your first installation, follow the [flashing guide](FLASHING.md) to install the C152 firmware. Once the watch runs Codex Watch, connect it to your PC with the USB data cable and open the Windows app.

On **Pair Device**, wait for **USB connected**, check the computer name and click **Pair Device**. The watch restarts and the app verifies the pairing. Repeat on each additional PC. Existing pairings and networks stay on the watch.

<img src="images/pair.png" width="760" alt="Pair Device showing a C152 connected over USB">

The first PC becomes the default. To use another paired PC, hold the yellow button for one second, swipe to that PC and tap its card when it’s online.

## 2. Connect to Wi-Fi

If the watch can already reach your PC over Wi-Fi, skip to [Check the connection](#3-check-the-connection). Otherwise, choose one of the following methods.

### From the PC

Leave USB connected. Open **Settings → Watch Wi-Fi**, click **Scan** and wait about four seconds. Choose a 2.4 GHz network, enter its password and click **Save Wi-Fi**.

The scan uses your PC’s Wi-Fi adapter. If Windows blocks scanning, review location access for desktop apps. If you prefer to keep location off or use a PC without Wi-Fi, type the network name or use phone setup.

<img src="images/settings.png" width="760" alt="Settings showing Watch Wi-Fi, startup, tray and software update controls">

### From a phone

1. Hold the blue button for **one second**. Scan **Join Wi-Fi** on the watch and join `StopWatch_01`. This local hotspot has no internet access. Stay connected if your phone asks.
2. Scan **Open Setup** when the second QR code appears. In the browser, open **Wi-Fi Networks → Add network**, select your network, enter the password and tap **Save network**.
3. Adjust volume, silent mode and vibration independently under **Sound & Vibration**. Tap **Done** to close the hotspot. It also closes after five minutes of inactivity.

![Blue button for phone setup and yellow button for paired PCs](images/controls.svg)

*Scan the code on your own watch. The illustration contains a demo code.*

## 3. Check the connection

Open **Status**. **Task monitoring → Running** means the service has started. Look for **Online** and **Listening to** followed by this PC’s name. Those indicators confirm that the watch is receiving updates over Wi-Fi. You can unplug USB.

<img src="images/status.png" width="760" alt="Status showing an online watch and three active chats">

If the watch stays offline, check that you selected the right PC and both devices share a trusted subnet. The network must allow communication between devices, IPv4 broadcasts and UDP port `18765`. Guest Wi-Fi may isolate connected devices.

## 4. Follow chats and switch PCs

| Watch control | What happens |
| --- | --- |
| Press yellow or blue on the watch face | Yellow goes to the previous chat and blue to the next. The list wraps in both directions. |
| Swipe left or right | Move between chats. The dots show your position. |
| Tap the watch face | Switch between weekly and five-hour usage limits and their reset times. |
| Hold yellow for one second | Open **Devices**. Swipe to an online PC and tap to select it. The watch verifies the connection before switching. |
| Hold blue for one second | Open Wi-Fi and device setup on your phone using the QR codes. |
| Press either button in a menu | Return to the watch face. |

On every **Offline** screen, a ring shows how long to hold the button. Release before the ring closes to cancel.

While a chat is running, the blue ring makes one clockwise turn per minute. When a chat finishes, its **Done** card comes forward for about five seconds. You can revisit it for five minutes without repeating the alert. A new turn in the same chat replaces the card immediately.

## 5. Manage startup and updates

Open **Settings** to choose how the Windows app runs.

- **Start with Windows** starts listening quietly in the system tray when you sign in.
- **Minimize to tray on close** keeps the listener running when you close the window. With the switch off, closing the window quits the app. **Quit** in the tray menu always stops the listener.
- **Software Update → Check for Updates** shows the available version, download size and changes. Select **Update Now** to download and verify the update, or **Later** to postpone it.

The app can retry through the GitHub API if the first connection fails. Both routes verify the signed manifest and need access to GitHub’s file servers. The app supports Windows HTTP proxies and explicit proxy scripts. It sends no proxy credentials.

### Updating from a browser

If you previously ran Codex Watch without installing it, choose **Quit** from the tray menu and run the downloaded installer under the same Windows account. Choose a separate installation folder. Your pairing and preferences carry over. An in-app update keeps the existing launch method. Run the installer to add the Start menu and Windows uninstall entries.

If you cannot reach GitHub from the app, use the installer in [Downloads](#downloads). Compare the SHA-256 hash of the file with the matching line in [Checksums](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/v1.1.4/SHA256SUMS.txt) before running it. In PowerShell, run `Get-FileHash -Algorithm SHA256 .\CodexWatch-1.1.4-win-x64.exe` in your download folder. Stop if the hashes differ.

## Privacy and components

Codex Watch is an independent community project. Each PC pairs separately. The CW3 protocol uses authenticated encryption for chat status and rendered titles. Legacy CW2 authenticates a single status without encryption. Use a trusted local network.

The Windows updater verifies an Ed25519-signed manifest and checks the EXE against its SHA-256 digest. The EXE has no Windows Authenticode signature.

[Firmware dependencies](firmware/THIRD_PARTY.md) · [Desktop notices](NOTICES/) · [Qt sources](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/v1.1.0/CodexWatch-Qt-Sources-6.10.3.zip) · [Replace libraries](tools/)

## Contributors

<a href="https://github.com/zhanglinhuijudy-816"><img src="https://avatars.githubusercontent.com/u/372176780?v=4&amp;s=96" width="48" height="48" align="middle" alt="">&nbsp;&nbsp;<strong>@zhanglinhuijudy-816</strong></a>

## Windows app release notes · [1.1.4](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/tag/v1.1.4) · Major Update

- Use one Windows installer for new installations and upgrades. Choose the install folder, whether to add a desktop shortcut and whether to start with Windows.
- Keep your watch pairing, computer name and preferences when you upgrade under the same Windows account.
- See the connected PC and active chat count at a glance in the redesigned Status view. Settings now stays in place while you check for updates.
