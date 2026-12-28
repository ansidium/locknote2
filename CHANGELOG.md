# Changelog

## 2.3.0 - Unreleased

- Updated password prompts, the command palette and Find in both themes. Hover, press and keyboard focus are independent. Navigate Find with Tab, search backwards with Shift+Enter and step through commands with the arrow keys.
- Corrected stale cursor positions after theme changes and missing status text in narrow windows.
- Edit Markdown in a single window. The caret and selection reveal the source punctuation. Ctrl+B and Ctrl+I still wrap the selection. The MD button and Ctrl+E preview are retired.
- Recover unsaved edits after reopening a protected EXE or `.ln2`. Encrypted drafts are written beside the note in the background. The first protected save is required.
- Preserve the original document during recovery, keep conflicting drafts intact and verify temporary files before replacement. Added process-termination tests on both Windows architectures.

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
