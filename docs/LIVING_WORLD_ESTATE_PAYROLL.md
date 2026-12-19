# Estate payroll and operating budget

Stacked on draft PR #22. Uses the existing fictional EstateEconomy account, not GTA cash, real payments or a second treasury.

## Try after native build validation

1. In F7 > Living World - Director > Estate staff, assign employees and set each salary (0–10,000 virtual dollars per accounting cycle; default 200). Every assigned employee is included even if unlinked, off duty, on break or unavailable. Removing a staff assignment removes its salary from future statements. Lieutenants are not included. No individual NPC money transfer is made.
2. In Estate budget, set a household operating cost (0–100,000 per cycle). Buy fictional Home, Garage, Vehicle and Business assets with the existing controls; their individual upkeep remains part of the same ledger. These are not physical game assets or automatically linked garage records.
3. Accounting starts automatically on first business purchase or explicitly with Start household accounting if a business or positive expense exists. Existing seed/reward controls affect the same virtual balance.
4. Every 20 minutes of elapsed game timer, outside a scripted mission, settle business revenue less asset upkeep, staff salaries and household costs atomically. No missed-cycle replay, no GTA-calendar equivalence, no partial payments. The first due statement is frozen on a blocked settlement (insufficient funds or account cap). Future salary/expense changes or purchases cannot modify it. Once settled, the next cycle starts at the settlement time. Only one outstanding statement is retained, not an accumulating debt schedule. Manual upkeep is refused once accounting starts.
5. The panel displays the forecast, pending frozen statement, closing cash and up to 12 settled statements (cycle number, gross revenue, total expenses, net, closing balance). The journal is a cycle summary, not a complete ledger of purchases, credits or contract rewards.

## Verification

New EstatePayrollTests and existing EstateStaffTests compiled and ran with GCC C++20 and -Wall -Wextra -Wpedantic -Werror. Exact local Git hashes matched published Economy, Staff and both test files. Cases include salary defaults and validation, reassignment, removal, invalid costs, insufficient funds, frozen arrears, balance cap, purchases during blocked settlement, no double settlement, journal wrap and timer wrap. CMake registers the new test. Full integrated CI, Windows/MSVC and live-game tests remain pending.

## Boundaries

Session only: no persistence of balance, employees, statements, physical vehicles or assets. No employment penalties, wage transfers, automatically calculated physical garage upkeep or real GTA money. Explicit director deserialization resets the virtual account together with the staff roster to prevent stale cycle amounts crossing sessions. Leave master unchanged.
