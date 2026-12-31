# reTerminal Sticky: Weather and Timers

Low-power firmware for the [Seeed Studio reTerminal Sticky](https://www.seeedstudio.com/reTerminal-Sticky-p-6861.html), an ESP32-S3 device with a 3.97" touch e-paper display. It does two things: shows the weather forecast and runs several timers at once, in seven themes and 13 languages. It needs only Wi-Fi: no account, API key, home server or companion app.

![Three themes on a reTerminal Sticky: futuristic, vintage and orbit](docs/images/device-mockup.jpg)

<sub>Mockup: screens rendered by the firmware's own drawing code, placed on a photo of the device. Photo from <a href="https://github.com/sira-fiinikkusu/reterminal-sticky-voice-companion">reterminal-sticky-voice-companion</a> (MIT).</sub>

## Contents

- [Features](#features)
- [Project status](#project-status)
- [Themes](#themes)
- [Languages](#languages)
- [Other screens](#other-screens)
- [Install on your device](#install-on-your-device)
- [Controls](#controls)
- [Configuration](#configuration)
- [How it saves power](#how-it-saves-power)
- [Architecture](#architecture)
- [Development](#development)
- [Troubleshooting](#troubleshooting)
- [Restoring the stock firmware](#restoring-the-stock-firmware)
- [Licence and credits](#licence-and-credits)

## Features

**Weather**

- Current conditions, today, tomorrow and the six days after that, all on one screen
- Today and tomorrow in detail: conditions and temperature every two hours, and a bar with the chance of rain for every hour. Today starts at the current hour and covers the next 16, tomorrow runs from 08:00 to midnight
- Temperatures, chance of rain, date and time of the last update
- Updates only when you press OK, to save battery
- If an update fails, the last forecast stays on screen, marked as not updated

**Timers**

- Up to six at once, sorted by end time
- Six one-tap presets, or any duration up to 23 h 59 min
- End time and minutes left, refreshed once a minute
- Audible alarm for up to two minutes, stopped by any button or touch
- Running timers are saved to flash and survive a reset

**Interface**

- Seven themes, each with its own fonts, frames, dividers, gauges and weather icons
- 13 languages, including a mirrored right-to-left layout for Arabic
- Light and dark versions of every theme
- Theme, language and light/dark are chosen on the device and remembered
- Touch and physical buttons
- 24-hour clock and degrees Celsius in every language

## Project status

Early release. Checked so far, on one unit with the SSD1677 display controller:

| Area | Status |
|---|---|
| Flashing, boot, Wi-Fi, forecast download, clock sync | Working on the device |
| Display refresh, battery gauge, entering deep sleep | Working on the device |
| Timer logic, daylight saving, forecast parsing, touch areas | Covered by automated tests |
| Every page in every theme and language: no missing characters, no cut text | Covered by automated tests |
| Translations | Written by an AI assistant, not yet reviewed by native speakers |
| Touch accuracy, alarm sound, light sleep during timers | Implemented, not yet verified on the device |
| SSD2677 display controller | Supported by the driver, not tested |
| Switching off on battery, starting with OK | Working on the device |
| Battery life | 3.4 mAh used in 83 hours unplugged on the test unit, with at least 5 starts and about 4 minutes of timers: 0.04 mA on average. The battery holds 750 mAh |

## Themes

Every theme comes in light and dark. Buttons stay in the same place in all of them.

| Modern | Fun |
|:---:|:---:|
| ![Modern theme](docs/images/theme-modern.png) | ![Fun theme](docs/images/theme-fun.png) |
| **Serious** | **Futuristic** (default) |
| ![Serious theme](docs/images/theme-serious.png) | ![Futuristic theme](docs/images/theme-futuristic.png) |
| **Ancient** | **Vintage** |
| ![Ancient theme](docs/images/theme-ancient.png) | ![Vintage theme](docs/images/theme-vintage.png) |
| **Orbit** | |
| ![Orbit theme](docs/images/theme-orbit.png) | |

## Languages

English (default), Italian, Spanish, French, German, Dutch, Portuguese, Brazilian Portuguese, Russian, Ukrainian, Japanese, Simplified Chinese and Arabic (Modern Standard).

![The twelve other languages in several themes](docs/images/languages.png)

Where a theme's font lacks a script, a matching companion font is used. The translations have not been reviewed by native speakers yet, so corrections are very welcome: every text is in [`tools/languages.py`](tools/languages.py).

## Other screens

| Settings | Update failed | Alarm ringing | Low battery |
|:---:|:---:|:---:|:---:|
| <img src="docs/images/settings.png" width="240" alt="Settings page with themes and languages"> | <img src="docs/images/weather-stale.png" width="240" alt="Old forecast marked as not updated"> | <img src="docs/images/timer-ringing.png" width="240" alt="Timer page while the alarm rings"> | <img src="docs/images/low-battery.png" width="240" alt="Low battery message"> |

All screens use sample data and are generated by the test suite.

## Install on your device

No experience needed: you install one tool, add your Wi-Fi details and run one command. Your Wi-Fi details are built into the firmware, so there is no ready-made file to download. For the same reason, **never share a firmware file you have built**.

> [!WARNING]
> Flashing replaces the stock firmware and its saved data. You can [restore the firmware](#restoring-the-stock-firmware) later, but not the data.

**You need:**

- A reTerminal Sticky and a USB-C **data** cable (some cables only charge)
- About 5 GB of free disk space and an internet connection
- A 2.4 GHz Wi-Fi network with WPA2 or WPA3, or an open one

The macOS steps are tested. The Windows and Linux steps follow the official PlatformIO instructions but haven't been tried with this project yet: please report any problem.

### 1. Install PlatformIO

PlatformIO builds the firmware and copies it to the device. Follow the section for your system.

<details open>
<summary><b>macOS</b></summary>

1. Open **Terminal** and install [Homebrew](https://brew.sh/) if you don't have it.
2. Run:

   ```bash
   brew install platformio
   ```

No USB driver is needed.

</details>

<details>
<summary><b>Windows</b></summary>

1. Install [Python](https://www.python.org/downloads/). If the installer offers **Add python.exe to PATH**, select it.
2. Download [get-platformio.py](https://raw.githubusercontent.com/platformio/platformio-core-installer/master/get-platformio.py): right-click the link and save it in your Downloads folder.
3. Open **PowerShell** (not as administrator) and run:

   ```powershell
   cd $HOME\Downloads
   python get-platformio.py
   ```

4. Make the `pio` command available:
   1. Open Start, search for **environment variables** and choose **Edit environment variables for your account**.
   2. Select **Path**, then **Edit**, then **New**.
   3. Paste `%USERPROFILE%\.platformio\penv\Scripts\`, move it to the top and select **OK**.
5. Close PowerShell and open it again.

Windows normally recognises the Sticky by itself. Only if no COM port appears in step 4 below, install the [CH343 driver](https://www.wch-ic.com/downloads/CH343SER_EXE.html) from WCH, the maker of the USB chip.

</details>

<details>
<summary><b>Linux</b></summary>

1. Install the basics. On Debian or Ubuntu:

   ```bash
   sudo apt install python3 python3-venv git curl
   ```

2. Install PlatformIO and make the `pio` command available:

   ```bash
   curl -fsSL -o get-platformio.py https://raw.githubusercontent.com/platformio/platformio-core-installer/master/get-platformio.py
   python3 get-platformio.py
   mkdir -p ~/.local/bin
   ln -s ~/.platformio/penv/bin/pio ~/.local/bin/pio
   ```

3. Allow access to USB devices without `sudo`:

   ```bash
   curl -fsSL https://raw.githubusercontent.com/platformio/platformio-core/develop/platformio/assets/system/99-platformio-udev.rules | sudo tee /etc/udev/rules.d/99-platformio-udev.rules
   sudo udevadm control --reload-rules
   sudo udevadm trigger
   ```

4. Sign out and back in. If the Sticky was connected, unplug it and plug it in again.

</details>

Check that it works. This should print a version number:

```bash
pio --version
```

### 2. Get the code

Either [download the ZIP](https://github.com/CiaccoDavide/reterminal-sticky-weather-and-timers/archive/refs/heads/main.zip) and extract it, or use Git:

```bash
git clone https://github.com/CiaccoDavide/reterminal-sticky-weather-and-timers.git sticky
cd sticky
```

If you used the ZIP, open the terminal in the extracted folder: type `cd ` with a space, drag the folder into the window and press Enter.

**On Windows**, use a short folder such as `C:\sticky`. The build creates long file paths, which can fail inside deeper folders.

### 3. Add your Wi-Fi and location

Make your private copy of the settings file:

| System | Command |
|---|---|
| macOS, Linux | `cp include/secrets.example.h include/secrets.h` |
| Windows | `copy include\secrets.example.h include\secrets.h` |

Open `include/secrets.h` in a text editor and change only the text between the quotes:

```c
#define WIFI_SSID "MyNetwork"
#define WIFI_PASSWORD "MyPassword"
#define LATITUDE "45.46"
#define LONGITUDE "9.19"
```

- To find your coordinates, right-click your town in [Google Maps](https://maps.google.com/): the first number is the latitude, the second the longitude. Two decimals are enough.
- If your password contains `"` or `\`, put a `\` before it.
- If you live outside Central Europe, also set `kTimezone` in `include/config.h`. Look up the text for your city in [this list](https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv).

### 4. Connect and flash

1. Connect the Sticky by USB and it turns on by itself.
2. In the project folder, run:

   ```bash
   pio run -t upload
   ```

The first time it downloads the build tools, so it takes several minutes. It's done when you see `[SUCCESS]`.

PlatformIO finds the device by itself. If you have several USB devices, run `pio device list`, look for `1A86:55D3` and name its port:

| System | Example |
|---|---|
| macOS | `pio run -t upload --upload-port /dev/cu.usbmodem1234` |
| Windows | `pio run -t upload --upload-port COM5` |
| Linux | `pio run -t upload --upload-port /dev/ttyACM0` |

### 5. First start

The Sticky restarts, connects to Wi-Fi and shows the forecast within about 10 seconds. Tap the gear at the bottom to choose theme and language.

If it shows "Weather offline", check `include/secrets.h` and repeat step 4.

### Updating later

Get the new code (`git pull`, or a new ZIP with your `secrets.h` copied into `include/`), then repeat step 4. Theme and language are kept.

### If flashing fails

| Message or problem | Solution |
|---|---|
| `pio` not found | Close and reopen the terminal. On Windows, check the Path step. On Linux, check that `~/.local/bin` is in your `PATH` |
| No port, or the device isn't listed | Try another cable and USB port, and press a button on the Sticky. On Windows, install the CH343 driver |
| `Permission denied` on Linux | Repeat the USB access step, then reconnect. Or add yourself to the port's group: `sudo usermod -a -G dialout $USER` (`uucp` on Arch), then sign out and in |
| Port busy | Close other programs using it, such as a serial monitor or Arduino IDE |
| File not found or path too long on Windows | Move the project to a short folder such as `C:\sticky` |
| "secrets.h is missing" during the build | Repeat step 3 |

## Controls

| Input | Weather page | Timer page | Settings page |
|---|---|---|---|
| **UP** | - | Go to weather | Go to weather |
| **DOWN** | Go to timers | - | Go to timers |
| **OK** | Update now | Start the duration being set | Go to weather |
| **Touch** | Switch page | Presets, duration, cancel, switch page | Theme, language, light/dark, switch page |

- The gear at the bottom opens the settings. A tap applies at once and is saved.
- **To turn it on, hold OK until it beeps**, about half a second. It then downloads a new forecast. For the timers, press **DOWN** right after: it is remembered until the update ends.
- It switches off by itself 10 seconds after the last input on the weather page, 30 seconds on the others. The picture stays on the screen, with the day it was last drawn.
- While timers run it stays on, and any button wakes it.
- On USB it can't switch off, so it sleeps instead and any button wakes it. Plugging in the cable also turns it on.
- While an alarm rings, any button or touch only stops the sound.
- While timers run, the screen returns to the timer page when idle.

## Configuration

Theme, language and light/dark can be changed on the device. Everything else is read at build time, so rebuild and flash after changing it.

**`include/secrets.h`** (private)

| Setting | Meaning |
|---|---|
| `WIFI_SSID`, `WIFI_PASSWORD` | Your network |
| `LATITUDE`, `LONGITUDE` | Forecast position. Two decimals (about 1 km) are enough |

**`include/config.h`**

| Setting | Default | Meaning |
|---|---|---|
| `kPresets` | Tea 4, Eggs 8, Pasta 10, Rice 15, Oven 30, Laundry 60 | Preset names and minutes (exactly six). An empty name uses the translated one |
| `kAlarmSeconds` | 120 | How long an alarm sounds |
| `kAlarmToneAHz`, `kAlarmToneBHz` | 2400, 3200 | The two alarm tones |
| `kTimezone` | Central European Time | POSIX time zone, including daylight saving |
| `kWifiTimeoutMs` | 10000 | Longest wait for a connection |
| `kIdleWeatherMs` | 10000 | Time awake after the last input, weather page |
| `kIdleMs` | 30000 | The same on the other pages |
| `kLowBatteryPercent` | 5 | Level at which only the low battery screen is shown |
| `kDefaultTheme` | 3 (futuristic) | Theme until one is chosen on the device |
| `kDefaultLanguage` | `"en"` | Language until one is chosen on the device |
| `kInvertColors` | `true` | Dark until light or dark is chosen on the device |
| `kFlipScreen` | `false` | Turn picture and touch by 180° |

If you live outside Central Europe, set `kTimezone` as well as the coordinates.

## How it saves power

| Situation | State | What happens |
|---|---|---|
| No timers, on battery | Off | Power is cut to the processor, screen and sensors. Only OK, or plugging in USB, turns it on |
| No timers, on USB | Deep sleep | Wakes for a button. Unplugging the cable switches it off |
| Timers running | Light sleep | Wakes once a minute for a quick refresh, and at each end time. Wi-Fi stays off |
| In use | Awake | Touch is powered. Wi-Fi is on only during an update |

- **Off instead of asleep:** on the test unit, deep sleep drew 26 to 31 mA, enough to empty the battery in little more than a day. The cause wasn't found, so the firmware releases the board's power latch instead. Only the clock chip, battery gauge and charger stay powered, and the forecast is kept in flash.
- **No automatic updates:** Wi-Fi is used only at start-up and when you press OK.
- **Short time awake:** half a minute awake with touch on can cost more than a forecast update, so on the weather page it switches off after 10 seconds.
- **Light sleep for timers:** the display driver needs a full, flashing refresh after deep sleep. Light sleep keeps its state, so minute-by-minute updates stay quick. A full refresh every 20 partial ones clears ghosting.
- **Short Wi-Fi sessions:** the access point is remembered to avoid a scan. An early on-device update took 3.8 s including clock sync.
- **Unused parts are off:** touch, microphone and SD card are unpowered during sleep.
- **No live clock:** showing the time would mean staying on all day.
- **Accurate timers:** the ESP32 sleep clock drifts, so it is corrected against the PCF8563 real-time clock at every wake.

### Measuring battery life

The firmware records the remaining charge when it starts and updates, at most once an hour, and keeps the last 64 readings. To measure real use:

1. Unplug the device and turn it on with OK to record the start.
2. Use it normally for at least two days.
3. Turn it on once more, then reconnect it. Open the serial monitor and reset the device:

```bash
pio device monitor -p PORT
```

The log is printed at start-up, one line per reading:

| Column | Meaning |
|---|---|
| `utc` | Unix time |
| `remaining_mAh`, `mV` | Battery charge and voltage |
| `external` | 1 if connected to USB |
| `awake_s`, `light_sleep_s` | Seconds awake and in light sleep since the previous reading |

## Architecture

```mermaid
flowchart LR
    wake([OK, USB, timer<br>or reset]) --> main[main.cpp]
    main --> net[net<br>Wi-Fi, HTTPS, NTP] --> weather[weather_parse]
    main --> timers[timers]
    main --> ui[ui + themes + lang<br>1-bit framebuffer]
    weather --> ui
    timers --> ui
    ui --> display[display<br>e-paper driver]
    main --> sleep([Off, or<br>light sleep])
```

| Path | Contents |
|---|---|
| `src/main.cpp` | Wake-up handling, interaction and choice of sleep mode |
| `src/timers`, `clock_logic`, `weather_parse`, `gfx`, `ui`, `themes`, `lang` | Hardware-independent code, tested on the computer |
| `src/fonts/`, `src/lang_data.cpp`, `src/lang_keys.h` | Generated by `tools/make_fonts.py` |
| `src/board`, `display`, `input`, `buzzer`, `clock`, `net`, `storage` | Hardware, network and flash |
| `components/` | Seeed Studio drivers for display, touch, clock and fuel gauge |
| `include/` | Configuration |
| `test/` | Automated tests and screen rendering |
| `tools/` | Texts of all languages, font and documentation image generators |

Weather comes from [Open-Meteo](https://open-meteo.com/) over HTTPS. The only outside services contacted are Open-Meteo, which receives your configured coordinates, and `pool.ntp.org` for the time.

## Development

Run the tests on your computer (a C++ compiler is required):

```bash
pio run -e sticky      # needed once: also downloads a library used by the tests
pio test -e native
```

The tests also write every screen to `preview/` as PGM images, so you can check layout changes without a device.

Regenerate fonts and texts, or the documentation images:

```bash
pip install pillow arabic-reshaper python-bidi
python3 tools/make_fonts.py      # downloads the source fonts the first time
python3 tools/make_images.py     # after running the tests
```

**Change or add a language:** edit `tools/languages.py` and run `make_fonts.py`. It includes the characters the texts need and joins Arabic letters. The settings page has room for one more language. A new script also needs a font in `COMPANIONS`.

**Add a theme:** choose its fonts in `THEMES` in `make_fonts.py`, add its drawing functions and a record in `src/themes.cpp`, raise `kThemeCount`, and add its name to each language. The settings page has room for seven themes, so an eighth needs a layout change.

The tests then check every theme and language for missing characters and text that doesn't fit.

## Troubleshooting

| Problem | What to check |
|---|---|
| No serial port | Use a data cable, not a charge-only one |
| "Weather offline" | Check `secrets.h` and that the network is 2.4 GHz, then press OK |
| "Not updated" | The last update failed. Press OK to retry. If the page shows only this message, the forecast is too old to use |
| Picture upside down | Set `kFlipScreen` to `true` |
| Unreadable language | Tap the gear at the bottom, then a language. In Arabic the gear is on the left |
| Wrong end times | Set `kTimezone` for your location |
| Date or "Today" is a day behind | The screen isn't redrawn while off. Turn it on with OK |
| Doesn't turn on | Hold **OK** until it beeps: UP and DOWN don't turn it on. If it still doesn't, charge it |
| Traces of old images | Normal on e-paper after quick refreshes. The next full refresh clears them |

For anything else, the serial monitor (115200 baud) logs each wake-up, update and refresh.

## Restoring the stock firmware

Use Seeed's [web flasher](https://www.seeedstudio.com/sticky/playground/official-firmware/) in desktop Chrome or Edge.

## Licence and credits

The project is released under the [MIT License](LICENSE). It includes work by others under their own licences:

- Hardware drivers and parts of the board code: [Seeed Studio](https://github.com/Seeed-Projects/OSHW-reTerminal-Sticky), MIT
- PlatformIO board definition: [reTerminal_Sticky_Bunny](https://github.com/limengdu/reTerminal_Sticky_Bunny) by limengdu, MIT
- Device photo: [reterminal-sticky-voice-companion](https://github.com/sira-fiinikkusu/reterminal-sticky-voice-companion), MIT
- Fonts: 19 families from [Google Fonts](https://fonts.google.com/), SIL Open Font License 1.1
- Weather data: [Open-Meteo](https://open-meteo.com/), CC BY 4.0

Full notices are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). This is an independent project, not affiliated with or endorsed by Seeed Studio.
