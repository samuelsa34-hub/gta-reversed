# Living World — Home & Life data-integrity recovery

This patch fixes silent data loss on malformed **module-level** JSON for properties, gang plans and lifestyle progress.

- Preserve the **entire original Home & Life JSON** if any entry is invalid; autosave returns the original verbatim instead of replacing all records with an empty state.
- Enter **read-only recovery** mode with an in-game warning and disable the editing/actions controls.
- Restore open/closed UI state independently from record parsing.
- Validate JSON integer property/room/gang codes **before** narrowing to an 8-bit enum. A code such as 256 must fail instead of becoming 0.
- Validate IDs and every device/gym minute entry before converting to uint32.
- Reject property names that differ only by ASCII casing, including during Restore().
- Portable WorldSystemsTests checks code boundaries and case-insensitive registry uniqueness.

**Still needed:** hardening the outer DebugModules.json whole-file write with atomic replacement and backup; validation on a Windows/MSVC full-game build; actual gameplay tests. This is metadata-only Home & Life, not playable 3D interiors or autonomous NPC routine AI.
