# Sub-agents — BLE Indoor Tracking

A set of 7 sub-agents (Claude Code format) with restricted scope and hard boundaries.
Each one can only touch its own domain; separation is enforced by tool restrictions
in the frontmatter (`tools:`) plus explicit prohibitions in the prompt.

## Installation

Copy the folder to the repository root:

```
ble-indoor-tracking/
└── .claude/
    └── agents/
        ├── orchestrator.md
        ├── iot-engineer.md
        ├── backend-engineer.md
        ├── frontend-engineer.md
        ├── integration-analyst.md
        ├── neo4j-ingester.md
        └── artifacts-analyst.md
```

Agents placed in `.claude/agents/` are scoped to the project; agents placed in
`~/.claude/agents/` are global to the user.

## Scope map (who can touch what)

| Agent               | Writes to                        | Reads docs/code | Neo4j graph     | Shell/build      |
|---------------------|----------------------------------|-----------------|-----------------|------------------|
| orchestrator        | — (nothing)                      | ✅              | read-only       | Cypher RO only   |
| iot-engineer        | `gateway/`                       | ✅              | read-only       | ✅               |
| backend-engineer    | `backend/` (+`infra/` controlled)| ✅              | read-only       | ✅               |
| frontend-engineer   | `frontend/`                      | ✅              | read-only       | ✅               |
| integration-analyst | `tests/integration/`             | ✅              | read-only       | ✅               |
| neo4j-ingester      | `neo4j/` + **the graph**         | ✅              | read + write    | ✅               |
| artifacts-analyst   | `docs/`                          | ✅              | read-only       | Cypher RO only   |

- **Neo4j graph**: all agents can run read-only Cypher queries (`MATCH ... RETURN`)
  for context. **Graph writes are exclusive to `neo4j-ingester`**
  (`CREATE`/`MERGE`/`SET`/`DELETE`/constraints).
- **Flashing firmware to gateways**: exclusive responsibility of `iot-engineer`
  (build + flash via PlatformIO). No other agent writes firmware to hardware.
- `orchestrator` and `artifacts-analyst` have `Bash` **only** for read-only
  Cypher — not for builds or file manipulation.

## Recommended cycle flow

```
orchestrator
   └─► (delegates prompts) ──► iot / backend / frontend  (implement + test)
                                        │
                                        ▼
                            integration-analyst  (validates contracts + e2e tests)
                                        │
                                        ▼
                             artifacts-analyst   (syncs docs/)
                                        │
                                        ▼
                              neo4j-ingester     (re-ingests graph + snapshot)
                                        │
                                        ▼
                     neo4j/context-snapshot.md  ◄── read by all in the next cycle
```

## Immutable contracts (the shared "source of truth")

Defined in `docs/ble-indoor-tracking-docs.md`; changes only via integration-analyst
+ orchestrator:

- MQTT: `location/gateway/{gateway_id}/scan` + readings payload.
- REST: `/tags`, `/gateways`, `/positions/*`, `/reports/*`.
- WebSocket: `positions:update`, `tag:alert`.
- MongoDB: collections `gateways`, `tags`, `positions`, `maps`.
