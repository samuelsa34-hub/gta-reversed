# Living World — headquarters and personal lieutenant offices

Stacked on draft PR #12. This introduces a session-only HQ roster in the existing F7 Director, without merging the separate mansion/guest PR #7 or introducing a second native activity controller.

## Gameplay prototype (after Windows build validation)

1. In F7 > Tools > Living World - Director > Headquarters, stand on foot in an existing accessible estate/interior off vanilla scripted missions. Mark the HQ center at CJ.
2. Create Lieutenant contacts under Contacts (trust >=60 for contracts), and optionally bind distinct recruited followers using PR #12.
3. In Headquarters select a contact and one of five department labels: Planning, Security, Transport/convoys, Estate management, Personnel. Stand at the intended office and assign it to that contact.
4. Up to seven offices may be assigned. Each must be within 120m horizontally and 25m vertically of HQ, with the same GTA area code. Offices may be on distinct floors but their presence volumes must not overlap. Moving HQ requires removing all offices first. Reassigning an office is transactional on validation failure.
5. The panel reports observed actor presence at each office (within 3m horizontally and 1.5m vertically, same area). It does not send actors there.
6. For an office briefing, bind the contact, record a Meeting invitation, capture a distant GPS waypoint and bring both CJ and the same lieutenant to their own office. Select GPS contract > Accept contract at assigned HQ office. The original trust, proximity, native identity and mission safety gates remain in force. The old field briefing button also remains available.
7. Verify wrong floor/area and different lieutenant rejection, multiple active contracts, failed office reassignment, individual office removal, unbinding/rebinding and reload cleanup. A department label has no autonomous gameplay behavior.

## Validation and limitations

The exact HeadquartersPolicy.h and HeadquartersTests.cpp blobs were compiled locally with g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror and the test executable exited 0. CMake registers the test for the shared portable suite. This does not establish native game compilation or in-game behavior.

No additional native task ownership or pointer references are introduced; the existing brief chat task is reused. No mansion assets, room furniture, autonomous office navigation, cross-area room graph, convoy command execution, offscreen simulation, or persistent office assignments are implemented. The office markers are separate from PR #7's activity stations until the pending branches are reconciled. Keep draft until Windows CI and gameplay validation. Do not merge to master prematurely.
