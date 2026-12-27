# Waxwing

A desktop music player built with C++ and Qt 6. It plays your own files and streams
from YouTube in one place, presented as a record player: your deck on the left,
your music on the right, your playlists on the shelf underneath.

Waxwing 2.0 is the new name and new interface of the app previously called Pulsify.

## Contents

- [Features](#features)
- [Requirements](#requirements)
- [Get the code](#get-the-code)
- [Build with CMD (Windows)](#build-with-cmd-windows)
- [Build with Qt Creator](#build-with-qt-creator)
- [Build on Linux](#build-on-linux)
- [Troubleshooting](#troubleshooting)
- [Optional services](#optional-services)
- [Keyboard shortcuts](#keyboard-shortcuts)
- [Source layout](#source-layout)
- [Third-party components](#third-party-components)

## Features

| Area | What it does |
| --- | --- |
| **Deck** (left) | Turntable, song title, seek bar, play controls, volume, and the Lyrics, Queue, Details and Expand buttons. |
| **Home** | Quick picks, your playlists, recently played, trending songs, discovery shelves and search results. |
| **Library** | Your own files, with a filter box, "Add files" and "Add folder". You can also drag files or folders onto the window. |
| **Playlist shelf** (bottom) | All your playlists. Click to open, drag a song onto one to add it, right-click to rename or delete. |
| **Queue / Details** | Slide in from the right. Drag rows in the queue to reorder. |
| **Expand** | Full view with the cover and record, or synced lyrics with timing adjustment. |
| **Settings** | yt-dlp, Google account, lyrics, Discord, and themes (presets, colours, gradients, background image). |

## Requirements

### To build

| Tool | Version |
| --- | --- |
| Qt | **6.12.1 recommended** (6.4 or newer), with Widgets, Network and **Multimedia** |
| CMake | 3.21 or newer |
| Compiler | C++17. On Windows with Qt 6.12: MinGW-w64 15.1, MSVC 2022 or MSVC 2026 |
| Ninja | Needed for the MinGW command-line steps below |
| Windows | Windows 10 (1809 or later) or Windows 11, for Qt 6.12 |

In the **Qt Online Installer** (choose *Custom installation*), select:

- **Qt > Qt 6.12.1**
  - **MinGW 15.1.0 64-bit** (or **MSVC 2022 64-bit** if you use Visual Studio)
  - **Additional Libraries > Qt Multimedia** (required, and easy to miss)
- **Build Tools** (called **Tools** in some installer versions)
  - **MinGW 15.1.0 64-bit** (the compiler itself, not needed for MSVC)
  - **CMake**
  - **Ninja**
- **Qt Creator** (for the Qt Creator steps)

MSVC users also need Visual Studio 2022 or newer, or its Build Tools, with the
**Desktop development with C++** workload.

### To run

| Tool | Needed for |
| --- | --- |
| [yt-dlp](https://github.com/yt-dlp/yt-dlp) | YouTube search and streaming. Waxwing offers to download it from a banner on Home. |
| A JavaScript runtime ([Deno](https://deno.com) recommended) | Reliable YouTube playback through yt-dlp. |
| Java 11 or newer | Only for the optional NewPipe engine. |

Playing your own files needs none of these.

## Get the code

```bat
git clone https://github.com/<your-username>/Waxwing.git
cd Waxwing
```

Or use **Code > Download ZIP** on GitHub and extract it.

## Build with CMD (Windows)

The commands assume Qt is installed in `C:\Qt`. Check the folder names under
`C:\Qt` and `C:\Qt\Tools`, and adjust the paths if yours differ.

### Option A: MinGW

**1. Open Command Prompt** (press `Win + R`, type `cmd`, press Enter).

**2. Put Qt and the build tools on the PATH** (lasts until you close the window):

```bat
set PATH=C:\Qt\6.12.1\mingw_64\bin;C:\Qt\Tools\mingw1510_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;%PATH%
```

**3. Go to the project folder** (the one containing `CMakeLists.txt`):

```bat
cd /d C:\path\to\Waxwing
```

**4. Configure:**

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.12.1\mingw_64
```

**5. Compile:**

```bat
cmake --build build --parallel
```

**6. Run the tests:**

```bat
ctest --test-dir build --output-on-failure
```

**7. Run the app:**

```bat
build\Waxwing.exe
```

**8. Make a folder you can copy to another PC** (optional):

```bat
mkdir dist
copy build\Waxwing.exe dist\
copy build\newpipe-bridge.jar dist\
windeployqt --release dist\Waxwing.exe
```

Share the whole `dist` folder, not only the `.exe`.

### Option B: MSVC

**1. Open** **x64 Native Tools Command Prompt for VS** from the Start menu.

**2. Add Qt to the PATH and go to the project folder:**

```bat
set PATH=C:\Qt\6.12.1\msvc2022_64\bin;%PATH%
cd /d C:\path\to\Waxwing
```

**3. Configure, compile and test:**

```bat
cmake -S . -B build-msvc -DCMAKE_PREFIX_PATH=C:\Qt\6.12.1\msvc2022_64
cmake --build build-msvc --config Release --parallel
ctest --test-dir build-msvc -C Release --output-on-failure
```

**4. Run the app:**

```bat
build-msvc\Release\Waxwing.exe
```

**5. Make a folder you can copy to another PC** (optional):

```bat
mkdir dist
copy build-msvc\Release\Waxwing.exe dist\
copy build-msvc\Release\newpipe-bridge.jar dist\
windeployqt --release dist\Waxwing.exe
```

## Build with Qt Creator

1. Open **Qt Creator**.
2. Choose **File > Open File or Project** (`Ctrl+O`).
3. Select **`CMakeLists.txt`** in the Waxwing folder.
4. On the **Configure Project** screen, tick **Desktop Qt 6.12.1 MinGW 64-bit**
   (or the MSVC 2022 kit), then click **Configure Project**.
5. Wait for CMake to finish. The **General Messages** pane should show no errors.
6. Click the **kit selector** (monitor icon, bottom left) and choose **Release**.
7. Build with **Build > Build Project** (`Ctrl+B`).
8. Run with the green **Run** button (`Ctrl+R`). Make sure the run target is
   **Waxwing**, not `test_playqueue`.
9. Optional: run the tests with **Tools > Tests > Run All Tests**.

To share the app, find `Waxwing.exe` in the build folder (shown under
**Projects > Build**), copy it and `newpipe-bridge.jar` into an empty folder,
then open **Qt 6.12.1 (MinGW 15.1.0 64-bit)** from the Start menu and run:

```bat
windeployqt --release C:\path\to\that\folder\Waxwing.exe
```

## Build on Linux

On Ubuntu 24.04 (its packaged Qt is 6.4):

```bash
sudo apt install g++ cmake ninja-build qt6-base-dev qt6-multimedia-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/Waxwing
```

## Troubleshooting

| Problem | Fix |
| --- | --- |
| `Could not find a package configuration file provided by "Qt6"` | Check the `CMAKE_PREFIX_PATH` folder exists and matches your kit. |
| `Qt6Multimedia` not found | Run the Qt Maintenance Tool and add **Qt Multimedia** for your Qt version. |
| `cmake`, `ninja` or `g++` is not recognized | Run the `set PATH=...` command again in the same window and check the folder names. |
| CMake picks the wrong compiler or generator | Delete the build folder and configure again. |
| `Qt6Core.dll was not found` when double-clicking the `.exe` | Run `windeployqt` as shown above. |
| MSVC error `C1128` (too many sections) | Run `set CL=/bigobj`, delete `build-msvc` and configure again. |
| `cannot open output file Waxwing.exe` | Close the running app, then build again. |
| YouTube songs don't play | Update yt-dlp in **Settings** and install Deno. |

## Optional services

- **Google sign-in** (to import your private playlists): create a "Desktop app" OAuth
  client in Google Cloud, then enter its ID and secret in the app's Google setup
  window, or load the JSON file Google lets you download.
- **Discord status**: create an application named **Waxwing** in the Discord developer
  portal and paste its ID into Settings, or add
  `-DWAXWING_DISCORD_CLIENT_ID=<your-id>` to the configure command. For a fallback
  picture when a song has no online cover, upload an art asset named `waxwing`.
- **Lyrics**: a Genius API token in Settings is optional.

## Keyboard shortcuts

| Key | Action |
| --- | --- |
| Space | Play / pause |
| Left / Right | Back / forward 5 seconds |
| Esc | Close the full view, Settings or side panel |
| Ctrl+O | Add files |
| Ctrl+N | New playlist |
| Ctrl+I | Import a playlist |
| Ctrl+F | Search (or filter, in Library) |
| Ctrl+L | Lyrics |
| Ctrl+Shift+I | Song details |
| Ctrl+T | Themes |

## Coming from Pulsify

On first launch Waxwing copies your library, playlists, settings, Google sign-in,
theme background and downloaded yt-dlp from the old app. It copies and never moves,
so the old installation keeps working.

## Source layout

```
src/main.cpp          start-up
src/mainwindow.h      playback, library, playlists, search and the Home feed
src/ui/               the interface: theme, motion, controls and pages
src/core/             library, queue, streaming, lyrics, Google, Discord, migration
assets/fonts/         bundled fonts and their licence texts
newpipe/              optional Java bridge for the NewPipe engine
tests/                play queue tests
```

## Third-party components

- **Figtree** and **Bricolage Grotesque** fonts, renamed "Waxwing Text" and
  "Waxwing Display": SIL Open Font License (texts in `assets/fonts/`).
- **[NewPipeExtractor](https://github.com/TeamNewPipe/NewPipeExtractor)**, bundled in
  `newpipe/newpipe-bridge.jar`: GPL-3.0. The jar also contains other libraries under
  their own licences.
- **[Qt](https://www.qt.io/licensing)**: used under its own licence terms.

YouTube streaming relies on third-party tools. Use it in line with YouTube's Terms
of Service and the copyright law where you live.
