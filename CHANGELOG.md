# Changelog

## 2.3.3 - 2026-12-29

- Keep table borders visible when cells wrap. The editor adjusts spacing as you resize the window or zoom.
- Retry opening a busy EXE briefly during an update. If the note stays locked or changes, LockNote stops before replacing it.

## 2.3.2 - 2026-12-29

- Right-click for quick edits and commands that match the selection or table.
- Format text from the toolbar and preview six heading levels. F6 focuses the toolbar.
- Insert Markdown tables from a grid, edit rows and columns, and move between cells with Tab or Shift+Tab.
- Continue numbered lists, bullets and tasks with Enter. Press Enter on an empty item to finish.
- Press Ctrl+, to preview fonts, switch themes and change wrapping or toolbar visibility. Saved EXE notes keep those preferences.

## 2.3.1 - 2026-12-29

- Update a closed EXE note from 2.2.0 or 2.3.0 via **File → Update another EXE note…** in a blank copy of 2.3.1. The note keeps its password. Choose **Keep a backup (.bak)** to retain the original after verification.
- Toggle strikethrough with Ctrl+Shift+X.
- Redo with Ctrl+Y or Ctrl+Shift+Z, jump to a line with Ctrl+G and insert local time and date with F5.
- Adjust zoom and word wrap in **View** for the current window. Line numbers follow actual line breaks at any zoom.
- Editor messages now follow the light or dark theme.

## 2.3.0 - 2026-12-29

- Edit Markdown directly in the note. Move the caret to a line to reveal its markup. Ctrl+B and Ctrl+I still work.
- Recover unsaved edits after a crash. After the first password-protected save, LockNote writes an encrypted draft next to the EXE or `.ln2` file. Recovery keeps the original intact until you save.
- Use Tab in Find, Shift+Enter to search backwards and the arrow keys in the command palette. Holding Enter no longer repeats Replace All.
- Fixed button feedback in both themes, keyboard activation of Cancel, and missing or stale status text.

## 2.2.0 - 2026-12-28

- Save an encrypted note inside its EXE with Ctrl+S or on close. A verified sibling file replaces the original. Failed writes leave the editor open.
- Open separate encrypted `.ln2` notes or save a copy. Plaintext exports require confirmation.
- Toggle local Markdown preview with Ctrl+E. Use Ctrl+B and Ctrl+I for emphasis. Import UTF-8, BOM-marked UTF-16 and legacy Windows text.
- Updated the title bar, light and dark themes, keyboard commands, search and password prompts. Fixed Unicode selection and replacement.
- Bounded undo history, removed obsolete dialogs and bitmap resources, and refreshed x86 and x64 packaging and tests.
- Builds are unsigned. Keep earlier EXE notes when updating. A forced exit can leave the prior file in an adjacent temporary copy.

## 2.1.1 - 2026-02-14

### Security
- Migrated file path operations to Unicode-safe WinAPI variants (`BeginUpdateResourceW`, `UpdateResourceW`, `CopyFileW`, `_wfopen_s`) to avoid ANSI/UTF-8 path corruption.
- Added bounded retry loops for helper writeback/erase operations to prevent unbounded waits on file lock failures.
- Added constant-time password comparison in the password change flow.

### Reliability
- Added strict error handling for module path retrieval, temp path creation, and helper process spawn failures.
- Normalized drag-and-drop filename handling to UTF-16 (`DragQueryFileW`) and UTF-8 conversion.

### Build and Toolchain
- Made C++ language mode configurable via `LockNoteCppLanguageStandard` (default `stdcpp20`, optional `stdcpp23preview`).
- Raised warning level to `/W4` and enabled UTF-8 source handling (`/utf-8`).
- Added workaround for MSBuild 17.14 `stdcpp23preview` metadata regression in CI.

### QA
- Added `scripts/windows-qa.ps1` for Debug/Release builds, optional code analysis, optional cppcheck, and smoke tests.
- Added `scripts/build-and-run-aes-smoke.ps1`.
- Added `tests/aeslayer_smoke.cpp` with round-trip and tamper-detection checks.
- Added GitHub Actions workflow `.github/workflows/windows-qa.yml` for automated Windows QA on push/PR.

### Upstream tracking
- Verified PR #6 (`steganos-oss/locknote2#6`) integration in this fork.
- Reviewed upstream open issues #3, #4, #5, #7, #8 and revalidated corresponding areas for regressions.
