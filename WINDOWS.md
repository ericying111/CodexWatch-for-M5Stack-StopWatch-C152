# Codex Watch for Windows

**Windows 10 or 11 x64 · Codex Desktop · M5Stack StopWatch C152**

The Windows app reads local Codex session activity and sends it to the paired C152 over your network. Check which chats are running, see when a reply is needed and keep an eye on usage limits while you’re away from your PC.

[Download the Windows x64 installer · 1.1.4](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/v1.1.4/CodexWatch-1.1.4-win-x64.exe) · [Checksums](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/v1.1.4/SHA256SUMS.txt) · [Watch setup](FLASHING.md)

## Install Codex Watch

Run the installer and choose a folder. You can add a desktop shortcut and choose whether Codex Watch starts when you sign in. Select **Install** or **Update Now**, then **Open Codex Watch**. No Python installation or watch firmware update is required.

<img src="images/install.png" width="740" alt="Codex Watch Setup with folder, shortcut and sign-in options">

If you previously ran Codex Watch without installing it, choose **Quit** from the tray menu and run the downloaded installer under the same Windows account. Choose a separate installation folder. Your pairing and preferences carry over. An in-app update keeps the existing launch method. Run the installer to add the Start menu and Windows uninstall entries.

To uninstall, quit Codex Watch from the tray, open the Apps list in Windows Settings and select **Codex Watch** and **Uninstall**. Your pairing and preferences stay on this PC.

## Pair Device

Connect the C152 with a USB data cable, confirm the computer name and choose **Pair Device**. Each PC gets its own key. For an additional PC, hold the yellow button for one second and select that PC on the watch.

<img src="images/pair.png" width="740" alt="Pairing a C152 over USB">

## Status

**Task monitoring** shows whether the service is running. **Codex** tells you if the app has detected local sessions. Look for **Online** and **Listening to** followed by the highlighted computer name to confirm the watch is connected over Wi-Fi. You can now unplug USB.

<img src="images/status.png" width="740" alt="An online watch following three active chats">

## Settings

Select **Scan** under **Watch Wi-Fi** and wait about four seconds for the PC to find nearby 2.4 GHz networks. Choose one, enter the password and save it to the watch over USB. If scanning is unavailable, type the network name or hold the blue button for one second to start phone setup.

Keep the PC and watch on the same trusted LAN. Set **Start with Windows** for silent startup and **Minimize to tray on close** to keep listening after you close the window.

<img src="images/settings.png" width="740" alt="Network, startup and software update settings">

Under **Software Update**, click **Check for Updates** to see the current status. If a newer version is available, review its size and notes, then choose **Update Now** or **Later**. If the app cannot connect to GitHub, [update once from your browser](README.md#updating-from-a-browser).

<details>
<summary>See a successful update check</summary>

<img src="images/update.png" width="740" alt="Settings after a successful check with the signed update information verified">

</details>

## Windows app release notes · [1.1.4](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/tag/v1.1.4) · Major Update

- Use one Windows installer for new installations and upgrades. Choose the install folder, whether to add a desktop shortcut and whether to start with Windows.
- Keep your watch pairing, computer name and preferences when you upgrade under the same Windows account.
- See the connected PC and active chat count at a glance in the redesigned Status view. Settings now stays in place while you check for updates.
