# LockNote 2

**One encrypted note, one Windows executable.** Keep a private journal, a recovery checklist or a few lines of Markdown on a drive you control. The editor travels with the note.

[Download x64](https://github.com/ansidium/locknote2/releases/download/v2.2.0/LockNote-2.2.0-x64.zip) · [Download x86](https://github.com/ansidium/locknote2/releases/download/v2.2.0/LockNote-2.2.0-x86.zip) · [Checksums](https://github.com/ansidium/locknote2/releases/download/v2.2.0/SHA256SUMS.txt) · [Русский](README.ru.md) · [Changes](CHANGELOG.md)

![A travel checklist in the dark Markdown reading view](docs/markdown-en.png)

## Your first note

1. Extract the ZIP. Keep a clean copy of `LockNote2.exe` for new notes.
2. Copy the EXE into a writable folder and give it a neutral name. The filename is visible to others.
3. Open it, write a note and press **Ctrl+S**. Choose a unique password and confirm it. Closing with unsaved edits also offers to save.
4. Close the window and reopen that same EXE to check your password. Back up the entire file.

**Updating an existing note?** Keep the old EXE. Replacing it with a new download erases the note. For a trusted old copy, open it with its password and transfer the text to a new blank EXE. Verify the new copy before retiring the old one. A forgotten password cannot be reset.

## Editing

| Action | Shortcut |
| --- | --- |
| Save the current document | Ctrl+S |
| Save a copy as `.ln2`, `.exe`, `.txt` or `.md` | Ctrl+Shift+S |
| Open a separate encrypted `.ln2` document | Ctrl+O |
| Toggle Markdown reading view | Ctrl+E or **MD** |
| Return to source | Esc |
| Bold or italic | Ctrl+B or Ctrl+I |
| Find and replace | Ctrl+F or Ctrl+H |
| Next or previous result | F3 or Shift+F3 |
| Search commands | Ctrl+Shift+P |

The reading view formats headings, emphasis, lists, tasks, quotes, code, highlights and simple tables. Wiki links and web links show their labels. Raw HTML stays inert. Images use alternative text. No external resources are fetched. The source remains editable and is what gets encrypted. Preview has a 1 MiB UTF-8 input limit and guards on formatting complexity.

Drop `.txt` or `.md` files onto the editor to create encrypted EXE copies beside the originals. Import accepts UTF-8 with or without a BOM and UTF-16 LE or BE with a BOM. For unmarked input that fails UTF-8 validation it tries the Windows system code page. Check the result before deleting any original. Text and Markdown exports are **unencrypted UTF-8**.

## Storage and trust

The default save writes an encrypted sibling file, reads it back and verifies the recovered text before replacing the EXE. Windows can keep the earlier executable image open until the process exits. A crash or interrupted cleanup can leave an `LNT*.tmp` file beside the note. Treat it as sensitive, especially after changing the password. It may still open with the earlier password.

The separate `.ln2` format lets you keep the editor and document apart. This fork reads an upstream Release payload in its compatibility suite. It does not update old executable notes in place or run imported executables.

Read the [security notes](SECURITY.md) before storing private data. This independent fork of [Steganos LockNote](https://github.com/steganos-oss/locknote2) distributes unsigned Windows builds.

## Build from source

On Windows 10 or 11, install Git, PowerShell 7 and Visual Studio 2022 Community or newer. Select **Desktop development with C++**, the x86/x64 MSVC tools, ATL, Windows SDK and vcpkg. No separate crypto or Markdown SDK setup is needed.

```powershell
git clone https://github.com/ansidium/locknote2.git
cd locknote2
pwsh -NoProfile -File ./scripts/windows-qa.ps1 -SkipCodeAnalysis -SkipSmoke -SkipCppcheck
```

The first build downloads dependencies using [vcpkg.json](vcpkg.json). The script discovers Visual Studio and uses its bundled vcpkg or an existing `VCPKG_ROOT`. It passes integration paths to MSBuild for this build only. Release outputs are `x64\Release\LockNote2.exe` and `Release\LockNote2.exe` (x86).

For the full pipeline, run the following in a disposable Windows session. UI tests open real windows, work on copies and exercise password prompts, failed saves, recovery and reopening. The package script checks both executables before writing ZIPs and checksums under `artifacts/release`.

```powershell
pwsh -NoProfile -File ./scripts/windows-qa.ps1
pwsh -NoProfile -File ./scripts/package-release.ps1
```

[Windows QA](https://github.com/ansidium/locknote2/actions/workflows/windows-qa.yml) · [Project goals](docs/ROADMAP.md) · [GPL v2 or later](LICENSE.txt)
