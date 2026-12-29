# Roll Manager user guide

## 1. Importing check-ins

*File > Import Check-ins...* (Ctrl+I), or drag a file onto the window.

Supported files: `.xlsx`, `.xlsm`, `.xls` (Excel 97-2003), `.csv`, `.txt`, `.tsv`, and HTML or
"XML Spreadsheet 2003" files saved as `.xls`. Password-protected workbooks and the old Excel 5.0/95
format are not supported. Save those as `.xlsx` first.

The import dialog shows:

- **Sheet / Header row**: which worksheet and which row holds the column names (default: row 1).
- **Encoding** (text files only): *Automatic* detects UTF-8 and the Chinese GB18030/GBK encoding.
- **Column mapping**: the column used for each field. *Name* and *Timestamp* are required.
  - *Timestamp* holds date and time, e.g. `20261229 08:31:05`. Real Excel date cells work too.
  - When date and time are in separate columns, map *Date* and *Time* (or *Date* and
    *Timestamp*).
  - *Identity* (optional) is a column that uniquely identifies a person (employee or card
    number). Without it, people are identified by name.
- **Time formats**: the text formats tried in order (`yyyy`=year, `MM`=month, `dd`=day, `HH`=hour,
  `mm`=minute, `ss`=second).
- **Check-ins to import**: the parsed result. **File contents**: the raw sheet.
- Rows without a name or with an unreadable time are skipped. *Show problems...* lists them.

Importing the same file twice does not create duplicates: a check-in with the same person and
the same timestamp is only stored once. Keep *Remember this mapping* ticked so that the next file
from the same system maps itself.

### When the export format changes

Nothing has to be rebuilt. Either map the columns by hand in the import dialog (and keep
*Remember this mapping* ticked), or add the new column names in *Settings > Import*. Columns that
are not mapped are stored as "other columns" and shown in the records view.

## 2. Check-in rules

*Tools > Settings > Check-in rules*:

- **Standard check-in time** (e.g. 09:00) and an optional **grace period**.
- **Working days**: Monday to Saturday by default.
- **Holidays** (separate tab): days that are not working days.

For each person and day, the **first** check-in decides the status:

| Situation | Status |
|---|---|
| first check-in at or before the threshold (+ grace) | Normal |
| first check-in after it | Late (minutes counted from the threshold) |
| working day without any check-in | Absent (reason optional) |
| today, before the threshold, no check-in yet | Not yet |
| non-working day | Day off (a check-in on that day is shown, never late) |

Later check-ins on the same day are shown as *Repeat* in the records view.

People are counted from their *start date* (*Employees* tab). For people added by an import this
is the first date in that import file. Inactive people are not expected to check in.

## 3. Absence reasons

In *Daily Attendance* select one or more absent people and click *Set absence reason...* (or
double-click a row). In the *Daily detail* grid of *Period Summary*, double-click an absent cell.

Pick a reason from the list or type your own, and optionally add a note. The list is edited in
*Settings > Absence reasons* (defaults: Health, Personal, Family, Other).

## 4. Views

- **Daily Attendance**: one day with counters (expected, normal, late, absent, absent with
  reason). Filter by department, status or text.
- **Period Summary**: *Today*, *Day*, *Week* (Monday to Sunday), *Month* or *Custom range*. The
  *Summary* view shows per-person totals (working days, present, normal, late, late minutes,
  absent by reason, attendance rate). The *Daily detail* view shows the status of each day in
  colour.
- **Check-in Records**: every imported record. Tick *Show calculated status* to add the status and
  late minutes, or untick it for the raw data. Records can be deleted here.
- **Employees**: add, edit, deactivate or delete people. Deleting a person can keep or remove
  their check-ins.

Tables can be sorted by clicking a column header. Ctrl+C copies the selected rows, which you can
paste into Excel.

## 5. Exporting

- *File > Export Report...* (Ctrl+E) or *Export to Excel...* in *Period Summary*: choose the
  period (today/day/week/month/custom) and department.
  - **Excel**: *Summary* sheet (always), optional *Daily detail* and *Check-ins* sheets. People are
    sorted by name.
  - **CSV**: one table (summary, daily detail or records), UTF-8 that Excel opens correctly.
- *File > Export Check-in Records...*: the records currently shown in the *Check-in Records*
  view, with or without status.

## 6. Data and backups

- Data folder: `%APPDATA%\roll-mgr` (shown in *Settings > General*). It contains `roll-mgr.db`
  (SQLite) and `roll-mgr.ini`.
- Portable mode: create a `data` folder next to `roll-mgr.exe`.
- *File > Back Up Database...* saves a copy. To restore, close the program and replace
  `roll-mgr.db` with the copy.
