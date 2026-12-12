# Living World — Director connected systems v0.2

This experiment extends PR #9's first GTA GPS contract, without modifying original GTA missions.

## The three linked systems

1. Lieutenant meeting contract: create a fictional lieutenant in the Contacts tab, trust at least 60, and give them a Meeting invitation. Read a valid map waypoint and click Accept selected lieutenant's meeting contract. On arrival, the simulation adds 2,500 virtual dollars, increases trust by up to 5 (capped at 100), and clears the invitation. Timeout is 20 minutes. There is NO actual NPC quest giver, dialogue or office meeting animation yet.
2. Police observer: enable the optional Observe GTA wanted-level increases control. The module reads CJ's native GTA wanted level each frame; when the level increases, off vanilla missions, the fictional evidence ledger receives a witness report. Rate limit: one report per 20 seconds; evidence expires after 10 minutes. No actual GTA wanted stars are set, and no real-world tracking is involved.
3. Estate accounting: purchase a virtual Business using virtual funds, starting a simulated business clock. Each elapsed 20-minute timer cycle posts one transaction equal to capped gross receipts from businesses minus all owned virtual asset upkeep. The simulation does not accumulate unbounded catch-up days; it rejects partial balance changes on insufficient funds and caps total virtual funds at 100 million. No GTA cash, real car, or building is changed.

## Portable tests

DirectorConnectedTests.cpp checks lieutenant role/trust/meeting requirements, wanted-level observation throttling including timer overflow, and revenue/upkeep accounting with insufficient-funds, balance-limit, profit and clock-wrap cases.
Previous FreeRoamContractTests.cpp tests waypoint geometry and mission timeouts. Neither replaces full-game Windows/MSVC compilation and in-game validation.

## Branch dependencies and limitations

The feature branch targets living-world/free-roam-contracts-v0.1 (PR #9), which depends on all-projects foundations PR #8, and then engine-v0.2. The mansion/convoy PRs (#6, #7) and safety/save PRs (#4, #5) still require reconciliation. Keep this PR in draft. Simulated relationships/economy reset after closing GTA; no persistence is claimed. This is not a finished household AI or intelligent police system.
