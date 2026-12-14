# Blitz runtime audit — throwaway host scripts

Back `docs/BLITZ_RUNTIME_AUDIT.md`. Standard library only (Python) plus the host C++ compiler (`g++`); nothing here is part of the
game build, of CI or of `python3 -m unittest discover -s tests` (no `test*.py` names, no package). `reference/` is only read.

| Script | What it does |
|---|---|
| `run_audit.py` | Builds `audit_primitives.cpp` (includes the port's `src/core/blitz_primitives.cpp` and `blitz_math.h`) next to `blitz_ref.h` (Blitz's `bbmath`, `bbstring`, `ftoa`, x87 `fistp`; the C runtime parts are marked MODEL) and prints PASS/DIFF per check |
| `run_collision_audit.py [--nan-skip]` | Copies the unmodified Blitz engine sources into a temporary folder, builds them with `shim/std.h` and the collision part of `world.cpp` (cut out by markers), and runs `collision_diff.cpp` (narrow phase, mesh collider, `World::update`, records, picks, line of sight, `EntityInView`) and `entity_diff.cpp` (entity commands and readouts) against the port's `src/engine/` code; every number is compared bit for bit. `--nan-skip` is the control run described in the report (BA-02) |
| `check_vector_generator.py` | Compares `tools/generate_blitz_vectors.py` `float_to_string` with the C++ `ftoa` model of `blitz_ref.h` on random floats |

The run against the Vita toolchain's `libm.a` (emulated CPU, third-party package) is described in the report's appendix and is not here.
