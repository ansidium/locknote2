# Security

## Reporting a problem

Use [GitHub private reporting](https://github.com/ansidium/locknote2/security/advisories/new) for this fork. Include your Windows version, architecture, application version and steps that reproduce the problem on a blank test note. Never send a real note, a real password or a memory dump containing private data.

## What the password protects

LockNote encrypts the saved text locally. The EXE still exposes its name, size, timestamps and program resources, including display preferences. The optional `.ln2` format also stores format and encryption settings outside the encrypted text. Use neutral filenames.

An EXE is a program. Only run copies you trust. A valid password cannot establish that the program itself is safe. For this release the publisher supplies SHA-256 checksums of the unsigned distribution ZIPs. A matching hash helps detect download errors. A checksum downloaded alongside a file does not establish the publisher's identity.

## Updating an EXE note

Use a blank copy of 2.3.1 from a trusted source. [Update another EXE note](README.md#update-an-exe-note) reads the old EXE as data without running it. The editor checks the password and copies the original encrypted text into the new EXE. The version check only identifies compatible files.

An open note, an existing `.exe.bak` or a pending recovery draft blocks the update. A wrong password stops the update before replacement. The original moves to `.exe.bak` before the new file takes its place. If that second rename fails, LockNote tries to restore the original name. By default, it deletes the backup only after checking the new version and encrypted text. **Keep a backup (.bak)** retains the old EXE and its password.

An interruption, verification error or failed cleanup can leave the backup on disk. Keep both files if present. If the EXE is missing, copy the backup to an unused `.exe` filename. Only open a trusted copy.

## While working

- Decrypted text and editing history live in process memory. Clipboard history, screen capture, crash dumps and paging can retain copies. Close the window and lock Windows before leaving your device.
- After the first protected save, edited notes can have a neighboring `.recovery.ln2` file. The draft uses the last saved password and KDF profile, including while a password change is pending. A verified draft can survive a crash, cancellation or failed cleanup. Its name, size and timestamps are visible. File deletion does not guarantee erasure on disk, in backups or on a synced drive.
- Recovery checks the source volume, file ID, size and modification time inside the encrypted draft. Moving a note to another filesystem or replacing the original may prevent automatic recovery. Treat both files as sensitive. Concurrent changes are checked before replacement. Use a directory you control because a process with write access can still race a file operation.
- Markdown is formatted locally. Links, HTML and image references do not launch other programs or download content.
- Import keeps the original unencrypted file. Exporting `.txt` or `.md` deliberately writes plaintext to disk. A temporary plaintext file may remain after an interrupted export.
- Saving requires permission to create and replace files in the document directory. A locked file, a changed copy or a device failure can prevent replacement. If saving fails, keep the editor open and save an encrypted copy to a different location.
- The previous EXE may remain in an adjacent temporary file while the editor runs. After interruption or a cleanup error it can remain on disk. A password change does not revoke earlier backups or an earlier temporary version.

Keep a tested backup. There is no password recovery service or remote unlock. The latest tagged release is the maintenance target for this fork.
