# VaultLog

![VaultLog screenshot](screenshot.png)

A cross-platform Markdown journaling app inspired by DayOne and built with C++17 and Qt 6 Quick for Omarchy / Linux (and portable to macOS and Windows).

## Features

- **Structured Markdown Storage**: Entries are saved atomically as plain `.md` files with YAML frontmatter in:
  `<DataRoot>/<Journal>/<YYYY>/<MM>/YYYY-MM-DD-EntryNumber.md`
  with attached images and PDFs stored under `<DataRoot>/<Journal>/<YYYY>/<MM>/Assets/`.
- **Multiple Journals & Filters**: Switch between journals discovered from your storage folder (with searchable emoji icons), filter by `#tags`, search across entries/weather/places, or view `Today`, `On This Day`, and `With Media`.
- **Interactive Map View**: View all geotagged journal entries on a pan/zoom OpenStreetMap slippy tile map (`Ctrl + M`) and jump straight to any entry from its pin.
- **PDF Printing & Export**: Export a full journal, a custom date range, or a user-specified file range to PDF (`Ctrl + P`) with embedded images and metadata.
- **Obsidian & DayOne Import/Export**: Import Obsidian vaults (`![[embeds]]`, YAML frontmatter, `#tags`) and DayOne `.zip` / `Journal.json` archives, or export journals back to DayOne `.zip` format.
- **Automatic Image Compression**: Images added via picker or drag-and-drop are auto-oriented, downscaled, and JPEG-compressed into `Assets/`.
- **Astronomical Moon Phase, Weather & Location**: Calculates daily moon phase and illumination offline, auto-detects or searches location (OpenStreetMap Nominatim), and fetches current or historical weather (Open-Meteo, no API key required).
- **Editable Entry Timestamp**: Adjust any entry's date and time; VaultLog updates the moon phase and relocates the file and its assets to the matching `YYYY/MM/` folder automatically.
- **Consecutive Day Streaks**: Tracks current streak, longest historic streak, and total entries.
- **Omarchy Live Theme + Custom Presets**: Follows `~/.local/state/omarchy/current/theme/colors.toml` and Hyprland corner rounding live, or switch between `Field Folio (Leather & Brass)`, `Holotape (Retro Cassette)`, `DayOne Dark`, `DayOne Light`, `Sepia Paper`, and `Nord`.
- **Cloud Storage & Notifications**: Point storage at any synced cloud folder (Dropbox, Google Drive, iCloud, Syncthing) or push/pull via `rclone`, with native desktop daily reminders.

## Keyboard Shortcuts

| Shortcut | Action |
| --- | --- |
| `Ctrl + N` | New journal entry |
| `Ctrl + S` | Save current entry |
| `Ctrl + E` | Cycle Edit / Split / Preview |
| `Ctrl + M` | Toggle Map View |
| `Ctrl + P` | Print / Export to PDF |
| `Ctrl + F` | Focus search bar |
| `Ctrl + ,` | Open Settings |
| `F1` / `?` | Toggle shortcut overlay |
| `Ctrl + Q` / `Q` | Quit VaultLog |

## Build, Test, and Install

```sh
./bin/build    # Builds build/myjournal with qmake6 + make
./bin/test     # Runs offscreen Qt Test suite
./bin/install  # Builds Arch package and installs to launcher
```
