@AGENTS.md

## Claude Code notes
- `AGENTS.md` (imported above) is the only source of project rules; keep notes here short and never repeat it.
- Use a task list for multi-step work; the last step is always verification (the tests that cover the change, CI green,
  plus line-number checks against the `.bb` source; no local full build, AGENTS.md).
- Commits, pushes and merges follow AGENTS.md hard rule 2 (owner in this session, or the maintainer for a worker's
  own branch).
