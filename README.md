# Roll Manager (roll-mgr)

A Windows desktop application (Qt 5.4) for managing staff **check-ins** recorded by a camera-based
check-in system. Import the system's Excel/CSV exports, see who was on time, late or absent, record
reasons for absences, and export daily, weekly and monthly attendance statistics to Excel.

![Daily attendance](docs/screenshots/daily-attendance.png)

## Features

- **Import** check-in exports in `.xlsx`, `.xls` (Excel 97-2003), `.csv`/`.txt`, plus the
  HTML-table and XML-Spreadsheet files that many systems save under a `.xls` name. The format is
  detected from the file contents, not the extension.
- **Flexible column mapping, no rebuild needed.** Columns are recognised by their names (English
  and Chinese names are built in, e.g. `Name`/`姓名`, `Department`/`部门`, `Timestamp`/`打卡时间`).
  You can add more names in *Settings > Import*. The import dialog shows a preview and lets you
  change the mapping by hand; unmatched columns are kept as extra information. Dates and times can
  sit in one column (default format `yyyyMMdd HH:mm:ss`, many others accepted) or in two.
- **Configurable identity column.** People are identified by name by default. Set an identity
  column (employee number, card number, ...) in *Settings > Import* once the export contains one.
- **Calculated status.** The first check-in of a person's day is **Normal** if it is at or before
  the *standard check-in time* (plus an optional grace period), otherwise **Late**. Working days
  without a check-in are **Absent**. Working days (default Monday to Saturday) and holidays are
  configurable.
- **Absence reasons.** Choose from a predefined list (Health, Personal, Family, Other, editable),
  or type a custom reason, and add a note.
- **Views**
  - *Daily Attendance*: one day, with counters for expected/normal/late/absent.
  - *Period Summary*: per-person statistics for today, a day, week, month or custom range, plus a
    colour-coded day-by-day grid.
  - *Check-in Records*: the raw imported data, with or without the calculated status.
  - *Employees*: the people expected to check in (added automatically on import).
- **Export** the statistics to Excel (summary, daily detail and records sheets, sorted by name) or
  CSV, and export the raw records.
- **Multi-language.** English is the default and Simplified Chinese is included. Other languages
  are added by dropping a translation file next to the program (see
  [docs/translating.md](docs/translating.md)).
- All data is stored in a local SQLite database. There is a portable mode, and there are no
  network or Excel dependencies.

| Period summary | Daily detail |
|---|---|
| ![Summary](docs/screenshots/period-summary.png) | ![Detail](docs/screenshots/daily-detail.png) |

| Import preview | Chinese UI |
|---|---|
| ![Import](docs/screenshots/import.png) | ![Chinese](docs/screenshots/period-summary-zh.png) |

## Getting started

1. Start `roll-mgr.exe`.
2. *File > Import Check-ins...* (or drag a file onto the window) and choose an export from the
   check-in system. Check the column mapping and the preview, then click **Import**.
3. Set the standard check-in time and working days in *Tools > Settings*.
4. Use *Daily Attendance* to review a day and record absence reasons; use *Period Summary* or
   *File > Export Report...* for weekly/monthly statistics.

Sample files with synthetic data are in [`samples/`](samples). See the
[user guide](docs/user-guide.md) for details.

## Building

Requirements: **Qt 5.4** (Qt Widgets, Qt SQL with the SQLite driver; Qt GUI private headers are
used for zip support) and a C++11 compiler (MinGW 4.9.1 or MSVC 2013). No other libraries.

### Windows (target platform)

Install Qt 5.4.2 for MinGW 4.9.1 (`qt-opensource-windows-x86-mingw491_opengl-5.4.2.exe`, which
includes the compiler), then:

```bat
scripts\build-windows.bat C:\Qt\Qt5.4.2\5.4\mingw491_32
```

This builds, runs the unit tests and creates a ready-to-ship folder in `dist\roll-mgr` (the
executable, Qt DLLs via `windeployqt`, MinGW runtime, translations and samples). Or open
`roll-mgr.pro` in Qt Creator.

### Linux (development)

```sh
mkdir build && cd build
qmake ../roll-mgr.pro && make -j
./tests/tst_core          # unit tests
./bin/roll-mgr
```

On Debian/Ubuntu you need `qtbase5-dev qtbase5-private-dev qttools5-dev-tools libqt5sql5-sqlite`.

### Continuous integration

GitHub Actions builds and tests on Linux with the real Qt 5.4.1/GCC 4.9, on Windows with the
official Qt 5.4.2/MinGW 4.9.1 installer (and uploads the packaged application), and on Windows
with MSYS2 Qt 5.15.

## Data location

- Default: `%APPDATA%\roll-mgr\` (`roll-mgr.db` database, `roll-mgr.ini` settings).
- **Portable mode:** create an empty `data` folder next to `roll-mgr.exe`. Everything is then
  stored there.
- *File > Back Up Database...* writes a copy of the database.

## Project layout

```
src/core/      import/export, database, attendance rules (no QtWidgets dependency)
src/app/       the Qt Widgets application
tests/         Qt Test unit tests + fixture files
translations/  Qt Linguist .ts files (rollmgr_zh_CN.ts)
samples/       synthetic example exports (.xlsx, .xls, .csv)
scripts/       Windows build/package script, sample generator, CI helpers
```

## License

MIT. See [LICENSE](LICENSE).
