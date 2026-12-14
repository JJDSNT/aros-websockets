---
id: ISSUE-0001
status: ready
priority: high
blockers: []
---
# W0 — libwebsockets port preparation

Selected engine: upstream libwebsockets. Follow [W0 plan](../research/W0-plan.md). Acceptance: existing AROS/contrib/Ports inventory, pinned upstream release and licenses, dependency and feature matrix, reproducible initial build configuration, AROS adaptation notes and explicit blockers. Proceed directly toward static and native shared deliverables; no candidate-selection gate. Distinguish cross-build from runtime evidence. No implicit API/ABI freeze or external repository changes. Implementation begins when owner resumes work.

## Express delivery boundary

Coordinate W0–W3 as WebSockets Express, with W3 as the formal first functional delivery cutoff. Apply the Express acceptance criteria in docs/roadmap.md, preserve the comprehensive upstream port scope and defer W4–W6 to subsequent owner review. No mandatory consumer migration.
