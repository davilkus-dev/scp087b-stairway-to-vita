# Syntax-check stubs

`soloud.h` (and the two headers that include it) is **not SoLoud**. It is a hand-written declaration of the part of the
SoLoud API that `src/engine/audio/mixer_soloud.cpp` uses, with the signatures of the package's pinned SoLoud commit as the
maintainer checked them, so that `clang -fsyntax-only` can parse our own code in a session that has neither VitaSDK nor the
package headers. It is never part of a build and says nothing about the real
package's signatures. See `docs/DECISIONS.md` D-141 for the command lines and what they prove.
