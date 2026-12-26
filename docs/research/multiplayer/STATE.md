# State of the branch (2026-12-26, 15:23 UTC): paused by the maintainer

All agents were stopped in the middle of their work at 15:21 UTC (account limit). **Nothing here is finished or playable.** The new
code is in no CMake list, so the game does not contain it yet; the one change to shipped code is `src/core/save_data.*`.

## Settled

- [DESIGN.md](DESIGN.md): layers, joining, how an original game is told from ours, our own wire, limits. Contracts:
  `src/net/transport.h`, `src/net/messages.h`, `src/game/multiplayer/mp_state.h`, `run_session.h`, `session.h`.
- The original runs no events, enemies, glimpses or endings in multiplayer. So **none of the 37 rebalanced numbers is read in a session**:
  balance needs no negotiation (report 06). The balance byte of the design can go.
- The host player simulates; the online server only makes rooms and passes datagrams on. C++17, sharing `src/net`.
- For original clients our host must start `SentMsgID` high (1,000,000,000): the original's own sessions end after about 28 minutes, when
  the counter reaches 100000, the "host closed" number (report 02; derived from the code, not observed).

## Reports

| Report | State |
|---|---|
| 01, 05 | written and checked by a second agent |
| 02, 03, 04 | written; the second reader was stopped (03 may hold part of its corrections) |
| 06, 07, 08, 10 | written, no second reader |
| 09 test infrastructure | **missing**: stopped |
| ../MULTIPLAYER_PROTOCOL.md | **missing**: to be put together from 01 to 05 |

Bug sweep: 157 raw findings of seven finders in `wip/wf_8ccefb76-e2f.json`: **not merged, not verified, duplicates inside**, not yet in
`docs/ORIGINAL_BUGS.md`.

## Code (partial, not reviewed, no tests of its own yet)

| Lane | There | Missing |
|---|---|---|
| classic wire | `blitz_stream`, `text_1252`, `classic_wire` | tests, review |
| our wire | `random.h`, `reliable`, `virtual_net` | `ee_wire`, tests, fuzz |
| online server | `siphash.h`, `relay_wire`, `online_server.h` | `relay_transport`, all of `server/`, tests, load and fuzz, security review |
| original text as the other side | nothing | UDP in `tests/bb_interp.py`, `tests/bb_multiplayer.py` |
| Vita network | `net_system`, `net_udp`, `net_ring.h`, `net_ip4.h`, `utf16.h` | ad-hoc, keyboard, ring test |
| simulation, session, run hooks | the contracts only | everything |
| menus | save data fields (name, address, cooldown; the last 31 reserved bytes, file 106..136) | screens, texts, app flow |
| player models, whole-run simulator | the one-line build fix of `docs/research/balance/sim` | everything |

Ran at the stop: every new `src/net/*.cpp` passes a syntax check with g++, `net_system.cpp`, `net_udp.cpp` and `save_data.cpp` with the VitaSDK
compiler; `tests/test_save_data.py` 24 tests pass; reference checksums pass. No build, no other test, no CI run.

## Next steps

1. Finish the wave 1 lanes, one after the other or in parallel as allowed: classic wire, our wire, interpreter, server, Vita.
2. Merge and verify the bug list, enter it as OB-060 and up BEFORE repairing anything.
3. Simulation and session, then the run hooks (report 08 section 7), menus, models.
4. Whole runs, both compatibility directions, security review, documents (D-200 to D-203, STACK.md), one CI run, draft pull request.

## Workflow runs (session_01NunGwmiLuaoEhV3XXY8XQJ)

The scripts with all prompts are in `wip/workflows/`; results of finished agents in `wip/*.json`. Resuming by run id works only while this
session's container lives; otherwise start the scripts again and point the agents at the files that exist.

| Run | Script | Returned |
|---|---|---|
| wf_b4e8c7de-e57 | mp-understand | 9 of 10 reports, 2 of 5 checks |
| wf_8ccefb76-e2f | mp-bug-sweep | all 7 finders; merge and verification not done |
| wf_ad8aa297-bb0 | mp-build-1 | none of 5 finished; partial files above |
| wf_6dc8f6b3-a7e | mp-build-2 | none of 5 finished; partial files above |
| wf_5846afbf-334 | mp-critique-and-sim | none of 6 finished |

`wip/` and this file are removed before the pull request is ready.
