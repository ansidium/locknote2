# LockNote 2 roadmap

## What to test before each release

- Block a save and verify that the previous file still opens and the unsaved text stays editable. Interrupt a draft write and check both the original and the last completed draft.
- Update test notes from 2.2.0, 2.3.0, 2.3.1 and 2.3.2 with and without a retained backup. Test a wrong password, a pending draft, an existing `.exe.bak` and an interruption between renames. Verify that the original remains recoverable.
- Check keyboard navigation, translations and message dialogs in both themes on packaged x86 and x64 builds.
- Check wrapping, zoom and undo in tables with long cells. Verify that zoom and word wrap leave line numbers and saved text unchanged.

## Next priorities

1. **Recovery.** Test disconnected drives, power loss and concurrent writers across filesystems. Let users inspect older temporary copies without deleting unfamiliar files.
2. **Accessibility.** Test Narrator, high contrast and moving windows between monitors at different scales. Test focus order in the formatting bar, table picker and settings.
3. **Performance.** Measure startup, memory after repeated edits, search time in large notes and package size for each architecture.

## Technology

Keep the native C++20 editor with Windows Rich Edit, WTL, Crypto++ and MD4C. Test document formats and recovery independently of the UI. Evaluate Rust for a specific component only if it improves safety or maintenance while preserving file compatibility, package size and the Windows build process.
