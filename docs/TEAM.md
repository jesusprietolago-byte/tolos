# TOLOS — Team Structure

## Project identity
- Project: TOLOS
- Physical device: Tolos Handheld
- Shared virtual world: Tolos World
- Virtual mascot category: Tolos Pet (provisional name; final pet name TBD)

## Team (OpenCode subagents)

Agents are defined in `.opencode/agents/*.md` and invoked via the `subagent` tool.
Project Lead (the main session) coordinates.

| Agent | File | Scope |
|---|---|---|
| firmware-engineer | `.opencode/agents/firmware-engineer.md` | `firmware/`, `shared/` portability |
| game-engineer | `.opencode/agents/game-engineer.md` | `sim/`, `shared/`, `tests/` |
| backend-engineer | `.opencode/agents/backend-engineer.md` | `shared/net/`, `docs/`, SQL |
| asset-designer | `.opencode/agents/asset-designer.md` | `assets/`, `tools/`, `docs/` |
| qa-engineer | `.opencode/agents/qa-engineer.md` | read-only + `tests/` |

## Collaboration protocol
1. Project Lead analyses and splits tasks into small, verifiable units.
2. Interfaces and contracts are defined before delegating interdependent work.
3. Each task is assigned to the appropriate specialist.
4. Independent tasks may run in parallel; never edit the same file concurrently.
5. Each specialist documents changes and tests.
6. Project Lead reviews and integrates.
7. QA performs independent verification.
8. Errors are fixed before closing a task or phase.

## Git discipline
- No automatic commits without review.
- Do not overwrite existing work.
- Do not change agreed architecture without Project Lead approval.
- Keep the two existing commits and history intact.
- Small, focused commits with clear messages.

## Documentation maintained
- `AGENTS.md` — general rules and team.
- `docs/TEAM.md` — this file.
- `docs/PROGRESS.md` — phase and task status.
- `docs/architecture.md` — technical architecture.
- `docs/protocol.md` — communication contracts.
- `docs/assets.md` — asset pipeline.
- `docs/decisions/` — architecture decision records.
