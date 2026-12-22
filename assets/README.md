# assets/

Everything in this folder (except hidden files and `README.md` notes) is packed into the VPK
with its relative path and is readable at runtime as `app0:/assets/<path>`.

Exception: `sfx/` holds inputs of the asset packs and is not packed by itself (D-190). See `docs/ASSETS.md`. Original media stay in
`reference/original/`; do not copy them here unconverted.

Paths must be lowercase-friendly and must not contain spaces, `;` or `=` (CMake rejects them).
