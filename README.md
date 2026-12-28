# LockNote 2

**One encrypted note, one Windows EXE.** Open the file with your password and edit Markdown offline. The editor travels with the note.

[Release 2.3.0](https://github.com/ansidium/locknote2/releases/tag/v2.3.0) · [Download x64](https://github.com/ansidium/locknote2/releases/download/v2.3.0/LockNote-2.3.0-x64.zip) · [Download x86](https://github.com/ansidium/locknote2/releases/download/v2.3.0/LockNote-2.3.0-x86.zip) · [SHA256SUMS.txt](https://github.com/ansidium/locknote2/releases/download/v2.3.0/SHA256SUMS.txt) · [Русский](README.ru.md)

**Never overwrite an EXE that contains a note.** To upgrade, use **Ctrl+Shift+S** in your old copy to save an encrypted `.ln2` if supported. Open it in 2.3.0 with **Ctrl+O** and save a new `.exe` copy. Keep the original until you’ve checked the new file.

![Editing a Markdown travel checklist in LockNote 2](docs/markdown-en.png)

## Your first note

1. Extract the ZIP and keep a blank `LockNote2.exe` for future notes.
2. Copy the EXE into a writable folder. Pick a neutral filename because anyone can see it.
3. Open the copy, type a note and press **Ctrl+S**. Choose a unique password and confirm it. **There is no password reset.**
4. Close and reopen the same EXE to check your password. Back up the entire file.

![Setting and confirming a password for a new note](docs/password-en.png)

## Editing

Markdown appears as you type. Move the caret to a line or select text to see its markup. LockNote saves the original Markdown, displays image descriptions and treats HTML as text. It never fetches linked content.

| Action | Shortcut |
| --- | --- |
| Save the current note | Ctrl+S |
| Save a copy and keep editing the original | Ctrl+Shift+S |
| Open an encrypted `.ln2` in another window | Ctrl+O |
| Toggle bold or italic in the editor | Ctrl+B or Ctrl+I |
| Undo | Ctrl+Z |
| Find or replace | Ctrl+F or Ctrl+H |
| Next or previous match | F3 or Shift+F3 |
| Next or previous match in the search field | Enter or Shift+Enter |
| Open the command palette | Ctrl+Shift+P |

In the palette, type to filter and use ↑, ↓, Page Up or Page Down to select a command. Press Enter to run it or Esc to close. Tab and Shift+Tab move between controls.

- **Copies.** Choose `.ln2` for a separate encrypted document or `.exe` to include the editor. Exports to `.txt` and `.md` are **unencrypted UTF-8**.
- **Import.** Drop `.txt` or `.md` files onto the editor to create encrypted EXE copies beside the originals. The originals remain unencrypted. LockNote reads UTF-8 and BOM-marked UTF-16. If a file without a BOM fails UTF-8 validation, it tries the Windows system code page.
- **Limits.** Both the UTF-8 text and any imported source file must fit within 64 MiB. The editor shows plain text if a note exceeds 1,048,576 UTF-16 code units, 8,192 formatting ranges or the nesting limit.

## Saving and recovery

**Save the current note with Ctrl+S first.** A new note has no automatic recovery until its first successful password-protected save. About 2.5 seconds after an edit, LockNote starts writing an encrypted draft beside the original, for example `Trip.exe.recovery.ln2`. The original stays unchanged. Edits made since the last completed draft can be lost. Draft metadata counts toward the 64 MiB limit.

After a crash, reopen the original file with its last saved password. **Yes** restores the draft as unsaved edits. Review them and press **Ctrl+S**. **No** discards the verified draft. **Cancel** leaves both files intact.

If a save fails, keep the editor open and save an encrypted copy elsewhere. If recovery reports a conflict, keep both files. An interrupted EXE save can leave an older `LNT*.tmp` copy that still opens with the previous password.

This independent fork of [Steganos LockNote](https://github.com/steganos-oss/locknote2) ships unsigned builds. Only run EXEs you trust. The checksums cover the original ZIPs. See [Security](SECURITY.md) and [Changes](CHANGELOG.md).

## Build from source

On Windows 10 or 11, install Git, PowerShell 7 and Visual Studio 2022 or newer with **Desktop development with C++**, the x86/x64 MSVC tools, ATL, Windows SDK and vcpkg.

```powershell
git clone --branch v2.3.0 --depth 1 https://github.com/ansidium/locknote2.git
cd locknote2
pwsh -NoProfile -File ./scripts/windows-qa.ps1 -SkipCodeAnalysis -SkipSmoke -SkipCppcheck
```

The first build downloads the dependencies listed in [vcpkg.json](vcpkg.json). Outputs are `x64\Release\LockNote2.exe` and `Release\LockNote2.exe` (x86).

For full checks, run the following in a disposable Windows session. UI tests open real windows. Packages and checksums go to `artifacts/release`.

```powershell
pwsh -NoProfile -File ./scripts/windows-qa.ps1
pwsh -NoProfile -File ./scripts/package-release.ps1
```

[Windows QA](https://github.com/ansidium/locknote2/actions/workflows/windows-qa.yml) · [Project goals](docs/ROADMAP.md) · [GPL v2 or later](LICENSE.txt)
