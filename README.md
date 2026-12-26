# Kimai Calendar

Thunderbird-style calendar (day / week / month) for Kimai timesheets. Qt 6.12 / Qt Quick.
Drag an entry to move it, drag its top/bottom edge to change its duration; the change is PATCHed to Kimai.

## Build / test
    cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=$HOME/Qt/6.12.1/gcc_64
    cmake --build build
    QT_QPA_PLATFORM=offscreen ctest --test-dir build

## Safety model (production use)
- **Read-only by default.** Writing must be switched on in Settings each session (never persisted);
  env `KIMAI_ALLOW_WRITE=1` is a dev shortcut.
- Only **move / resize** (PATCH of `begin`/`end`) is implemented. Create and delete do not exist in the code.
- Every write goes through `KimaiClient::guardWrite()`: master switch AND per-operation switch AND
  the operation listed in `KimaiClient::kImplementedOps`.
- Optimistic UI with rollback when the server rejects the change.
- `tools/kimai_readonly_check` (GET-only, max 3 requests) verifies connectivity/auth without touching data.

## Adding "create" / "delete" later
1. Add `createTimesheet(...)` / `deleteTimesheet(id)` to `KimaiClient`; first line: `if (!guardWrite(OpCreate, id)) return;`
2. Add the flag to `kImplementedOps` (e.g. `OpUpdate | OpCreate`).
3. `SettingsDialog.qml`: remove `enabled: false` on the matching checkbox.
4. UI: use `kimai.canCreate` / `kimai.canDelete` to show/enable the gesture (e.g. drag on empty area in
   `CalendarView.qml`, a Delete button in the detail dialog in `Main.qml`).
5. Add a model method (`TimesheetModel::addEntry/removeEntry`, operating on `m_all` then `rebuild()`),
   a mock endpoint in `tools/mock_kimai.py` and tests.

## Dev tools
- `tools/mock_kimai.py` — local mock API (`u`/`s` credentials; `MOCK_FAIL_PATCH=1` rejects PATCH).
  Run the app with `KIMAI_URL=http://127.0.0.1:18080 KIMAI_USER=u KIMAI_SECRET=s`.
- Dev hooks (`-DKIMAI_DEV_HOOKS=ON`, default): `KIMAI_SCREENSHOT=file.png`, `KIMAI_DRAG=x0,y0,x1,y1`.
  Turn off with `-DKIMAI_DEV_HOOKS=OFF` for release builds.

## Windows (Qt Creator)
1. Install Git for Windows, Qt 6.8 or later (e.g. MinGW or MSVC kit) and Qt Creator.
2. Qt Creator: File > New Project > Import Project > Git Repository Clone, then open `CMakeLists.txt` and pick a kit.
3. Settings (server URL etc.) are per machine and are not part of the repository.
