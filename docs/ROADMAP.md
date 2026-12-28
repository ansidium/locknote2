# A small editor for private notes

The goal is to take a single file to another Windows computer, unlock it offline and edit the same note. A user should be able to close the editor, copy the file to a new folder and recover the exact text with the original password.

## Release criteria

- The default save stays in the EXE. The separate encrypted file format stays optional.
- A blocked save must preserve both the previous file and the editable text. Reopening must recover the latest successful save.
- Markdown is a view over the source. Reading a note must never contact a server or interpret embedded HTML as an application.
- Writing, finding text, saving and unlocking must work from the keyboard. Every shipped language must pass source and compiled resource checks.
- A Windows developer can build with Visual Studio Community, ATL and the pinned dependencies. Each package ships one native executable plus notices.

## Next priorities

1. **Recovery after interruption.** Test unplugged drives, power loss and competing writers on additional filesystems. Design explicit recovery for orphaned earlier copies without automatically deleting unfamiliar files.
2. **Reading and editing.** Preserve reading position between views. Extend table layout, heading navigation and accessible task lists. Test Narrator, high contrast and movement between monitors at different scales.
3. **Performance.** Track startup, memory after repeated edits, time to search large notes and size of each architecture. Keep source editing usable when a document exceeds the preview budget.

## Technology

The current release uses C++20, native Windows controls, WTL, Crypto++ and MD4C. The Markdown renderer loads the system Rich Edit library on demand. The editor and crypto library ship in one executable.

Keep format and recovery tests independent of the UI. Revisit Rust if a bounded component can demonstrate a maintenance or memory-safety benefit while preserving interoperability, package size and the Windows build instructions. A full rewrite would put the save path, native controls and document compatibility through another migration at once.
