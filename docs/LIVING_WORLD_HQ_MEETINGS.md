# Living World — collective HQ meetings

Stacked on draft PR #16. F7 > Tools > Living World - Director > HQ meeting introduces a session-only meeting room, marked participant positions, attendance observation and a manual collective briefing.

## Try after Windows build validation

1. Configure HQ, assign personal offices and departments, and bind at least two distinct recruited followers to their lieutenant contacts.
2. In HQ meeting, mark the room center at CJ (within 120m horizontally, 25m vertically of HQ, same GTA area).
3. Select each lieutenant and mark a reachable position within 8m horizontally and 1.5m vertically of the room center. Positions must be more than 3m apart horizontally. They are floor markers, not furniture or chair animations.
4. Convene the marked participants (2–7, all linked to live recruited followers). A two-minute deadline starts. Every ten seconds, eligible absent followers may receive a native walking task toward their individual positions, subject to the same-floor, local-distance and free-task-slot checks.
5. CJ must remain alive, on foot, off scripted missions, with zero wanted level, no active Living World contracts and within 35m of the room on the same local floor. Participants must remain linked and alive. Attendance requires actual position within 1.5m horizontally and vertically of each marked point, on foot, same area.
6. When everyone is present and CJ is within 8m horizontally and 1.5m vertically of the room center, begin the briefing. Free-task participants receive a short native chat gesture request. Review existing department labels; this does not create assignments or dispatch orders. Finish manually after at least ten seconds of continuous attendance, before the overall deadline.
7. Test missing actors, different floors, overlapping positions, occupied priority tasks, CJ leaving, participant loss, deadline, cancellation, reload and a second meeting. Office routine requests and new GPS contracts are blocked during an active meeting. Already issued tasks are not forcibly cancelled.

## Validation and boundaries

The new portable policy and tests were compiled locally with g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror and the executable exited 0. Published Git blob hashes match the tested files. CMake registers the new test. Tests cover participant identity/count, attendance and CJ requirement, briefing duration, cancellation, timeout, and timer wrap.

No Windows game build or runtime test has been completed. Group AI may supersede tasks; pathfinding, simultaneous attendance and chat animations require actual game testing. No new interior, seats, voiced dialogue, autonomous department orders, remote simulation, or integration with PR #7 mansion activity controller. Keep draft and leave master untouched.
