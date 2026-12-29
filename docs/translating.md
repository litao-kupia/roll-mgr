# Translating Roll Manager

All visible text is English in the source code and is translated with the standard Qt tools.
Simplified Chinese (`zh_CN`) is included.

## Using a translation

The program looks for files named `rollmgr_<code>.qm` in:

1. the `translations` folder next to `roll-mgr.exe`;
2. the `translations` folder inside the data folder (`%APPDATA%\roll-mgr\translations`).

Every file found there appears in *Settings > General > Language*. The new language is used after
a restart. Dates and weekday names follow the selected language too. Qt's own texts (standard
buttons such as *Cancel*) come from Qt's `qt_<code>.qm` / `qtbase_<code>.qm`, which the Windows
package copies into the same folder.

## Adding a language (no rebuild needed)

1. Copy `translations/rollmgr_zh_CN.ts` to `translations/rollmgr_<code>.ts`, e.g.
   `rollmgr_ja.ts`, and change `language="zh_CN"` in the second line to the new code.
2. Open it in **Qt Linguist** (`linguist.exe`, part of Qt) and translate every message. Keep the
   placeholders `%1`, `%2`, `%n` and the HTML tags.
3. *File > Release* in Linguist (or `lrelease rollmgr_<code>.ts`) produces `rollmgr_<code>.qm`.
4. Put the `.qm` file into the `translations` folder next to `roll-mgr.exe` and pick the language
   in *Settings*.

To have the language built with the program, also add the `.ts` file to `TRANSLATIONS` in
`src/app/app.pro`.

## Updating translations after code changes

```sh
lupdate -no-obsolete src -ts translations/rollmgr_zh_CN.ts
```

New messages are marked *unfinished* and show in English until they are translated.
`scripts/ts_fill.py` fills a `.ts` file from a Python dictionary, which is handy for bulk work.

## Column names in import files

The names used to recognise import columns (e.g. `姓名`, `部门`, `打卡时间`) are not part of the
translation. They are configured in *Settings > Import* and work whatever language the UI uses.
