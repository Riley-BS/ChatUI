# TikTok Bridge Tutorial (with pictures)

This guide shows how to set up the TikTok bridge for ChatUI, step by step.
The bridge is a small Python program that runs on a PC.
It reads your TikTok LIVE chat and sends it over your Wi-Fi to Beat Saber on the Quest.

![How the TikTok bridge works: TikTok LIVE to your PC to Meta Quest](images/01-overview.png)

## What you need

- A **Windows 10 or 11 PC** (macOS and Linux also work; the commands are almost the same).
- **Python 3.9 or newer** on the PC. Step 2 installs it.
- The **ChatUI files** on the PC (the `ChatUI-main` folder with the `bridge` folder inside). Step 1 gets them.
- A **Meta Quest** with the ChatUI mod installed (`ChatUI.qmod` version 0.2.0 or newer, for Beat Saber `1.45.3_30054`).
- The **PC and the Quest on the same Wi-Fi network** (your home Wi-Fi).
- A **TikTok account that is LIVE** right now. The account must be public.

> The bridge is free and open source. It uses the TikTokLive library to read public LIVE chat.
> It sends the chat only on your local network. Nothing goes to another server.

---

## Step 1 — Download the bridge files

The bridge files are in the ChatUI GitHub repository, in the `bridge` folder.
You do not need to build the mod. You only need the two files in that folder.

![Download ZIP from the green Code button on GitHub](images/02-download-zip.png)

1. Open [https://github.com/Riley-BS/ChatUI](https://github.com/Riley-BS/ChatUI) in Chrome or Edge.
2. Click the green **Code** button.
3. Click **Download ZIP**.
4. Open your **Downloads** folder.
5. Right-click the file `ChatUI-main.zip`, click **Extract All**, then click **Extract**.
6. Open the extracted folder `ChatUI-main`. It contains a folder named `bridge`.

The bridge folder has these two files:

- `bridge/tiktok_bridge.py` — the bridge program.
- `bridge/requirements.txt` — the list of Python packages it needs.

**Other way:** if you use Git, run `git clone https://github.com/Riley-BS/ChatUI.git`.
(If the ZIP extracted to `ChatUI-main\ChatUI-main`, use the inner folder that contains `bridge`.)

**Check:** the folder path looks like `C:\Users\You\Downloads\ChatUI-main`.
Inside it you see `bridge`, `README.md`, and other folders.

---

## Step 2 — Install Python on the PC (Windows)

The bridge needs Python. Install it one time.

![Download Python from python.org and tick Add python.exe to PATH in the installer](images/03-python-installer.png)

1. Open [https://www.python.org/downloads/](https://www.python.org/downloads/) in Chrome or Edge.
2. Click the big yellow **Download Python 3.x** button.
3. Open the file you downloaded (`python-3.x-amd64.exe`).
4. **Important:** on the first installer window, tick the box **Add python.exe to PATH** at the bottom.
   Click on the words to tick the small square.
5. Click **Install Now**.
6. If Windows asks "Do you want to allow this app to make changes?", click **Yes**.
7. Wait for the install to finish, then click **Close**.

**Check that Python works:**

1. Press the **Windows** key.
2. Type `cmd` and press **Enter**. A black **Command Prompt** window opens.
3. Type this command and press **Enter**:

   ```
   python --version
   ```

4. You should see `Python 3.x.x` (for example `Python 3.14.6`).

**If you see an error** like `'python' is not recognized` or the Microsoft Store opens:
you did not tick **Add python.exe to PATH**. Run the installer again and tick the box.

**On macOS or Linux:** install Python 3 from python.org or your package manager.
Use `python3` and `python3 -m pip` instead of `python` in the commands below.

---

## Step 3 — Open a terminal in the ChatUI-main folder

The bridge commands must run inside the `ChatUI-main` folder.

**Windows 11 (easy way):**

1. Open the `ChatUI-main` folder in File Explorer.
2. Right-click on an empty space inside the folder.
3. Click **Open in Terminal**. A terminal window opens in that folder.

**Windows 10:** hold **Shift** and right-click an empty space in the folder, then click **Open PowerShell window here**.

**Or use Command Prompt:** open Command Prompt and type `cd` with your folder path:

```
cd /d C:\Users\You\Downloads\ChatUI-main
```

Change the path to the real place where you extracted the folder.

**Check that you are in the right folder.** Type this and press **Enter**:

```
dir bridge
```

You should see `requirements.txt` and `tiktok_bridge.py` in the list, like in the picture below.

---

## Step 4 — Install the TikTokLive library (one time)

![Run python -m pip install -r bridge/requirements.txt in the ChatUI-main folder](images/04-terminal-install.png)

1. In the terminal window, type this command and press **Enter**:

   ```
   python -m pip install -r bridge/requirements.txt
   ```

2. Wait. Python downloads and installs the TikTokLive package and its helpers.
3. When you see **Successfully installed TikTokLive-...**, the install is done.

Notes:

- Run this command from the `ChatUI-main` folder, because it reads `bridge/requirements.txt`.
- Use `python -m pip` (not only `pip`). It works even when `pip` is not in PATH.
- You only install it once. Skip this step on the next stream.

**If you see** `can't open file 'bridge/requirements.txt'`: you are in the wrong folder.
Go back to Step 3 and open the folder that contains `bridge`.

---

## Step 5 — Start the bridge

![Start the bridge with your TikTok username and write down the address it prints](images/05-start-bridge.png)

1. Find the TikTok **@name** (username) of the account that is LIVE. Example: `@yourname`.
   Use the @name, not the display name. They can be different. The @name is in the profile link: `tiktok.com/@yourname`.
2. In the terminal (in the `ChatUI-main` folder), type this command and press **Enter**:

   ```
   python bridge/tiktok_bridge.py --user "@streamer_name"
   ```

   Replace `streamer_name` with your TikTok @name. For example:

   ```
   python bridge/tiktok_bridge.py --user "@tiktok"
   ```

   Keep the quotes. PowerShell treats `@` as a special symbol without them.
3. Add `--events` at the end if you also want to see gifts, follows, and shares:

   ```
   python bridge/tiktok_bridge.py --user "@streamer_name" --events
   ```

4. Wait a few seconds. The window shows lines like these:

   ```
   [bridge] ChatUI bridge listening on 0.0.0.0:8765
   [bridge] Set 'TikTok Bridge (PC IP:8765)' in ChatUI to 192.168.1.50:8765
   [bridge] connected to TikTok @streamer_name
   ```

5. **Write down the address** from your own window. It looks like `192.168.1.50:8765`.
   Your numbers can be different. The address is your PC's local IP address, a colon, and the port `8765`.

What the lines mean:

| Line | Meaning |
| --- | --- |
| `listening on 0.0.0.0:8765` | The bridge is open on port 8765 and waits for the Quest. |
| `Set 'TikTok Bridge ...' to ...` | This is the address you type in the ChatUI settings (Step 7). |
| `connected to TikTok @...` | The bridge found the TikTok LIVE and reads its chat. |
| `[chat] name: text` | A viewer wrote a comment. |
| `connection error, retrying...` | TikTok refused the connection. See Troubleshooting. |

**Keep this window open** during the whole stream. If you close it, the chat stops.
Press **Ctrl + C** in the window when you want to stop the bridge.

---

## Step 6 — Allow Python through Windows Firewall

When the bridge starts for the first time, Windows can show a **Windows Security Alert**.
The Quest cannot reach the bridge if you block it.

![Tick Private networks and click Allow access on the Windows Firewall prompt](images/06-firewall.png)

1. Look for the **Windows Security Alert** window. It may open behind the terminal, so check your taskbar.
2. Tick **Private networks**, such as my home or work network.
3. Click **Allow access**.
4. Do **not** tick "Public networks".

**If you closed the window or did not see it:**

1. Open **Windows Security** (search for it in the Start menu).
2. Click **Firewall & network protection**.
3. Click **Allow an app through firewall**.
4. Click **Change settings** (you need admin rights).
5. Find **Python** in the list. Tick **Private**. Click **OK**.

---

## Step 7 — Set the address in Beat Saber on the Quest

![In ChatUI settings set Chat Platform to TikTok and type the bridge address](images/07-quest-settings.png)

1. Put on the Quest and start **Beat Saber**.
2. From the main menu, open **Mod Settings**, then open **ChatUI**.
3. Click the **Chat Platform** box and pick **TikTok** from the list.
4. Click the **TikTok Bridge (PC IP:8765)** box.
5. Delete the old text (`192.168.1.100:8765`) with the keyboard backspace.
6. Type the address from your PC window, for example `192.168.1.50:8765`.
   - Use the **.** and **:** buttons next to the field to add the dot and the colon.
   - Your numbers can be different. Always use the address from your own PC window.
   - Keep the `:8765` at the end. It is the port.
7. Close the settings or wait in the menu. The setting saves when you change it.

**Look for this message in the chat:**

```
Connected to TikTok bridge at 192.168.1.50:8765
```

It can take up to 15 seconds. If the mod cannot connect, it shows a status message and tries again every 5 seconds.

**Note:** the PC and the Quest must be on the same Wi-Fi network.
If the PC is on a cable and the Quest is on the same router's Wi-Fi, that is also fine.

---

## Step 8 — Check that it works

![Left: the PC bridge window says mod connected. Right: the chat appears in Beat Saber.](images/08-connected.png)

1. Look at the PC bridge window. You should see:

   ```
   [bridge] mod connected from ('192.168.1.73', 51234)
   ```

   This means the Quest found your bridge. The numbers in brackets are the Quest's IP address and its connection number. They can be different.

2. Ask a friend to write a comment in your TikTok LIVE chat (or comment from a second phone or account).
3. The PC window prints the comment:

   ```
   [chat] alex_99: hello from TikTok!
   ```

4. Beat Saber also shows the comment on the chat screen.

If a comment shows in the PC window but not in Beat Saber, look at Troubleshooting below.

---

## Step 9 — Next time you go LIVE

Do these short steps for every stream:

1. Start your TikTok LIVE stream.
2. Turn on the PC. Make sure it uses the same Wi-Fi as the Quest.
3. Open a terminal in the `ChatUI-main` folder and start the bridge with your @name:

   ```
   python bridge/tiktok_bridge.py --user "@streamer_name" --events
   ```

   Wait for `[bridge] connected to TikTok @...`.
4. Start Beat Saber. ChatUI connects to the bridge by itself, if the address is still the same.
   Look for `Connected to TikTok bridge at ...`.
5. Keep the terminal window open during the stream. Press **Ctrl + C** when you finish.

**If the PC's IP address changes** (for example after a router restart), the PC window prints a new address.
Go to **Mod Settings → ChatUI** and type the new address in **TikTok Bridge (PC IP:8765)**.
To see your PC's IP address yourself, open Command Prompt and run `ipconfig`. Look at **IPv4 Address** for your Wi-Fi adapter.

---

## Troubleshooting

| Problem | Cause | Fix |
| --- | --- | --- |
| Quest chat says `TikTok: cannot reach bridge 192.168.x.x:8765. Is tiktok_bridge.py running on your PC?` | The bridge is not running, the address is wrong, the firewall blocks it, or the devices are on different networks. | Keep the bridge window open. Check the address in ChatUI matches the PC window exactly. Allow Python in Windows Firewall (Step 6). Use the same Wi-Fi. Turn off VPN on the PC. |
| Quest chat says `TikTok: set the bridge address (PC IP:8765) in ChatUI settings` | The TikTok Bridge field is empty. | Type the address from the PC window into **TikTok Bridge (PC IP:8765)** (Step 7). |
| PC window repeats `[bridge] TikTok connection error: ... The requested user '...' is not capable of going LIVE ...` | The name is wrong, or you used the display name instead of the @name. | Use the exact @name from the profile link (`tiktok.com/@name`). The display name can be different. Example: display name `Wingull`, @name `enchantingrooster`. |
| PC window repeats `[bridge] TikTok connection error: ... retrying...` | The account is not LIVE, the name is wrong, the stream is private or restricted, or TikTokLive is outdated. | Check that the account is LIVE right now. Use the exact @name. Update the library with `python -m pip install -U TikTokLive` and start the bridge again. Some accounts or regions block third-party tools; try another LIVE account to test. |
| Terminal says `argument --user: expected one argument` | PowerShell treats the `@` sign as a special symbol, so the name is lost. | Put quotes around the name: `--user "@streamer_name"`. Or leave out the `@`: `--user streamer_name`. |
| Terminal says `'python' is not recognized...` or opens the Microsoft Store | Python is not installed, or it is not in PATH. | Install Python again and tick **Add python.exe to PATH**. Or type `py` instead of `python`. |
| Terminal says `'pip' is not recognized...` | pip is not in PATH. | Use `python -m pip install -r bridge/requirements.txt`. |
| `ModuleNotFoundError: No module named 'TikTokLive'` | The library is not installed for this Python, or you used another Python. | Run `python -m pip install -r bridge/requirements.txt` from the `ChatUI-main` folder. |
| `can't open file ... tiktok_bridge.py: No such file or directory` | The terminal is not in the `ChatUI-main` folder. | Run `cd /d C:\Users\You\Downloads\ChatUI-main` (your path), or open the terminal in the folder (Step 3). Check with `dir bridge`. |
| PC window shows `mod connected`, but Beat Saber shows no comments | Nobody wrote a comment yet, the TikTok link failed, or the mod is not on TikTok platform. | Write a test comment from another phone or account. Check the PC window shows `[chat] ...`. Check **Chat Platform** is **TikTok**. |
| Comments show on the PC but not in Beat Saber | The Quest is not connected to the bridge, or the Quest is on another network. | Check the chat for `Connected to TikTok bridge at ...`. Re-enter the address. Check both use the same Wi-Fi. |
| It worked before, now it does not connect | The PC got a new IP address, or Windows Firewall blocks Python. | Read the address that the bridge prints now and type it in ChatUI (Step 7). Check the firewall rule (Step 6). |
| Nothing connects and the PC is on Wi-Fi with a guest network or VPN | Guest networks and VPNs can block devices from talking to each other. | Use your main home Wi-Fi for the PC and the Quest. Turn off VPN on the PC. |

---

## How it works (short version)

1. `tiktok_bridge.py` logs in to the TikTok LIVE of your @name with the TikTokLive library.
2. It listens for new comments (and gifts, follows, shares if you added `--events`).
3. It sends each message as one line of text to port `8765` on your PC.
4. ChatUI on the Quest connects to `PC IP:8765` over your Wi-Fi and shows the messages in Beat Saber.

The bridge only reads the chat. It does not send messages to TikTok.

## Credits

- [TikTokLive](https://github.com/isaackogan/TikTokLive) by isaackogan — reads the TikTok LIVE chat.
- Original ChatUI mod by laynia_x.
- ChatUI YouTube/TikTok version and the bridge by Riley-BS.
