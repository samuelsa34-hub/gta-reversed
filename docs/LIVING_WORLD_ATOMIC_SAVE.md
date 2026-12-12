# Living World — safe writes for DebugModules.json

The original GTA Reversed debug module manager overwrote DebugModules.json every 5 seconds using a truncating ofstream. A malformed full JSON file could therefore be replaced by an empty state after failed parsing.

## Changes
- On loading an unreadable or malformed JSON document, block **all automatic writes for the lifetime of that DebugModules instance** and leave the user's original bytes untouched.
- The serializer re-reads and validates the current disk JSON before writing. If it has been corrupted outside the game or its root is not a JSON object, saving is blocked.
- Unknown future/third-party module state fields are retained in the object when rewriting known modules.
- Each successful write first atomically saves the previous file's bytes to DebugModules.json.bak, then writes the new file to a sibling .tmp and atomically replaces the main file. Under Windows this uses MoveFileExW(REPLACE_EXISTING | WRITE_THROUGH); on other systems the same-directory rename is used.
- Failure to read the existing file or create its backup prevents replacement. I/O errors are logged.
- Added a portable DebugStateFileIOTests suite testing first-time save, overwrites, backup history and failed-write preservation.

## Limits
- This is a **single-process/single-writer** storage strategy. Two simultaneous game processes writing the same file are not supported.
- The backup holds one *previous* valid write, not an unlimited version history. A crash or power failure may still require manual recovery.
- File-write tests run outside the GTA engine. A Windows/MSVC full-game compilation and in-game save/reload testing are required before merging the PR.
- The Home & Life and garage module-level recovery fixes remain separate and complementary.
