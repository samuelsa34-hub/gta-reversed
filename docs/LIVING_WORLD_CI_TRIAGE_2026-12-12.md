# CI triage — 2026-12-12

Representative historical GitHub Actions logs:
- [HouseSocialRuntime C2039](https://github.com/samuelsa34-hub/gta-reversed/actions/runs/48958591952): obsolete CPed::m_nAreaCode field; GetAreaCode() is used in the current integration branch.
- [Convoy test macro](https://github.com/samuelsa34-hub/gta-reversed/actions/runs/48964211198): CHECK called with four arguments; current source wraps the braced aggregate expression in parentheses.
- [Director roster](https://github.com/samuelsa34-hub/gta-reversed/actions/runs/48963573502): older cpp used singular binding names after the header had moved to multi-lieutenant bindings; current integration uses ClearBoundLieutenants consistently.
- [Unity duplicate](https://github.com/samuelsa34-hub/gta-reversed/actions/runs/48964134966): ReadPlayerWaypoint duplicate; PR #46 already merged into integration.
- [Vehicle pool constness](https://github.com/samuelsa34-hub/gta-reversed/actions/runs/48951835812): const CVehiclePool cannot call non-const GetAllValid; current integration uses auto*.
- [Checkout failure](https://github.com/samuelsa34-hub/gta-reversed/actions/runs/48953010663) and [CodeQL checkout failure](https://github.com/samuelsa34-hub/gta-reversed/actions/runs/48953010653): unavailable historical ref, git exit 128, not a compiler or security finding.

Current integration revision inspected: 45cd39913407133c9a43ea1190208d41b79b5719. Source-level fixes confirmed by reading files; no claim that latest Windows matrix or static analysis passed.

This PR only adds workflow-level concurrency for Living World branches: new revisions supersede old runs for the same workflow, event and ref. Push and PR runs remain independent, separate PRs cannot cancel one another, other branches use unique run IDs, and all Debug/Release, Unity/NoUnity and static-analysis variants remain configured. No test disabled, no failure ignored, no stale run manually retried. Cancellation reduces obsolete workload; it cannot repair a missing Git ref or recover earlier results. A cancelled old revision must never be treated as a successful build. Validate current-head workflow results before merging features. Avoid continuing to push to superseded feature branches; reconcile or retire them separately after review.
