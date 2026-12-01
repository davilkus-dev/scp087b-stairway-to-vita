@AGENTS.md

## Claude Code notes

- `AGENTS.md` (imported above) is the single source of project rules; keep tool-specific notes
  here short and do not duplicate it.
- Use a task list for multi-step porting work; the last step is always verification
  (build/tests as listed in AGENTS.md, plus line-number checks against the `.bb` source).
- Before large reads, prefer `grep -n` on the `.bb` sources (after `tr -d '\r'`) and
  `docs/SOURCE_MAP.md` over reading whole files; `game.bb` is ~5.9k lines.
- Never stage, commit or push unless the owner asks in the current session.
