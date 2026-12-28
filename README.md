# LockNote 2

**One encrypted note, one Windows executable.** Keep a private journal, a recovery checklist or a few lines of Markdown on a drive you control. The editor travels with the note.

[Download x64](https://github.com/ansidium/locknote2/releases/download/v2.2.0/LockNote-2.2.0-x64.zip) · [Download x86](https://github.com/ansidium/locknote2/releases/download/v2.2.0/LockNote-2.2.0-x86.zip) · [Checksums](https://github.com/ansidium/locknote2/releases/download/v2.2.0/SHA256SUMS.txt) · [Русский](README.ru.md) · [Changes](CHANGELOG.md)

The downloads above are **2.2.0**. Build `main` to try the **2.3.0** editor and encrypted crash recovery shown below.

![A checklist with Markdown visible on the line being edited](docs/markdown-en.png)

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
| Bold or italic | Ctrl+B or Ctrl+I |
| Find and replace | Ctrl+F or Ctrl+H |
| Next or previous result | F3 or Shift+F3 |
| Search commands | Ctrl+Shift+P |

Markdown appears as you type. Move the caret into a line or select text to reveal its punctuation. Headings, emphasis, lists, tasks, quotes, code, highlights and link labels stay in the same editor. The saved note retains the Markdown source. HTML stays inert and images use their descriptions. No external resources are fetched. Large or complex notes fall back to plain text above 1,048,576 UTF-16 units, 8,192 formatting ranges or the nesting limit.

Drop `.txt` or `.md` files onto the editor to create encrypted EXE copies beside the originals. Import accepts UTF-8 with or without a BOM and UTF-16 LE or BE with a BOM. For unmarked input that fails UTF-8 validation it tries the Windows system code page. Check the result before deleting any original. Text and Markdown exports are **unencrypted UTF-8**.

## After a crash

Press **Ctrl+S** once to protect a new note. Until the first successful password-protected save, edits exist only in memory. For a protected EXE or `.ln2`, LockNote starts a background checkpoint about 2.5 seconds after an edit. It writes an encrypted `<filename>.recovery.ln2` next to the note. The latest keystrokes may be missing if the process stops before the write completes.

Reopen the original file and enter its last saved password. **Yes** restores the draft as unsaved edits. Review them and press **Ctrl+S** to commit. **No** deletes the verified draft and opens the saved version. **Cancel** exits with both copies intact. A successful save or explicit discard retires the draft.

If recovery reports a conflict, keep both files. LockNote leaves the unexpected draft alone. Save an encrypted copy elsewhere before resolving the conflict. A checkpoint cannot replace a backup.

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
