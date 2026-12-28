# LockNote 2 roadmap

## What to test before each release

- Block a save and verify that the previous file still opens and the unsaved text stays editable. Interrupt a draft write and check both the original and the last completed draft.
- Check keyboard navigation, language resources and the packaged executables on x86 and x64.
- Verify that revealing and hiding Markdown leaves the saved source intact.

## Next priorities

1. **Recovery.** Test disconnected drives, power loss and concurrent writers across filesystems. Let users inspect older temporary copies without deleting unfamiliar files.
2. **Accessibility.** Test Narrator, high contrast and moving windows between monitors at different scales. Improve heading navigation and task lists.
3. **Performance.** Measure startup, memory after repeated edits, search time in large notes and package size for each architecture.

## Technology

Keep the native C++20 editor with Windows Rich Edit, WTL, Crypto++ and MD4C. Test document formats and recovery independently of the UI. Evaluate Rust for a specific component only if it improves safety or maintenance while preserving file compatibility, package size and the Windows build process.
