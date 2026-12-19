# Director persistence — version 1

Stacked on draft PR #23. The Director uses the existing DebugModules.json serialization mechanism; it does not modify native GTA saves or cash. It stores logical values only.

## Saved
- Virtual estate balance, asset records and next ID, accounting activation, number of settled cycles, last 12 settled statements and any frozen unpaid statement.
- Social contacts with stable IDs, next ID, names, roles, trust and invitations.
- HQ center, lieutenant office positions and duties.
- Staff assignments, roles, GTA-clock shifts, workplace and optional guard patrol point, salary, household cost.

## Restore and migration
The prior window-only object (empty or only a boolean open flag) migrates to an empty version-1 director. Version-1 JSON is parsed with bounded integers, finite coordinates, fixed journal size, collection limits and exact object schemas. Native policies validate IDs, duplicate names/records, contact roles, office separation, staff positions, patrols, salaries and journal cycles into temporary value-only state before replacing the live model. Unknown versions or invalid parsed data enter read-only recovery: the original parsed object is returned unchanged by Serialize, and the director cannot edit or simulate. Back up DebugModules.json before attempting repair. This is not a guarantee against filesystem corruption, malformed whole-file JSON or crashes during the parent application's save operation.

On successful load, all staff and lieutenant pointers are unbound and routines are disabled. Rebind appropriate recruited followers manually. Active contracts, meeting sessions and room/seat markers, native tasks, police ledger, vehicle references and current transport state are not restored. The garage module's existing independent metadata serialization is unchanged. This is startup restore, not an in-game hot reload feature.

Accounting restarts its elapsed-time clock on first update. Non-due statements begin a fresh 20-minute cycle; a frozen pending statement remains immediately due and can settle once funds/cap permit. No offline accrual, no missed-cycle replay, no duplicate payment on repeated update. Only logical balance and history persist; no wages transferred to GTA NPCs.

## Verification
Locally compiled and executed DirectorPersistenceTests, EstatePayrollTests and EstateStaffTests with GCC C++20 and -Wall -Wextra -Wpedantic -Werror. Exact local hashes match the final published five policy headers and three test files. Coverage includes successful restore, stable IDs, payroll and journal wrap, frozen debt retry, duplicate/cross-role rejection, invalid positions/salary/costs, transactional economy rejection and reference cleanup when replacing a staff roster.

DirectorSaveCodecTests adds JSON round-trip and malformed input cases; CMake includes it when the optional nlohmann_json package is available. The dependency is not installed in the local test environment, so these JSON tests have not run here. Native Windows compilation and actual DebugModules.json read/write/restart are not yet verified.

Manual validation: create contacts, offices, staff and assets; accumulate a pending statement; close/restart GTA and verify values, cleared native links, disabled routines and pending debt retry. Test legacy window-only state, unsupported version, invalid numeric type, duplicate contact, invalid role reference and preservation of the rejected module object. Back up actual configuration first. Keep draft and leave master unchanged.
