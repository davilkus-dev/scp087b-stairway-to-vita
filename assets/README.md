# assets/

Everything in this folder (except hidden files and `README.md` notes) is packed into the VPK
with its relative path and is readable at runtime as `app0:/assets/<path>`.

Empty until the asset pipeline is designed — see `docs/ASSETS.md`. Original media stay in
`reference/original/`; do not copy them here unconverted.

Paths must be lowercase-friendly and must not contain spaces, `;` or `=` (CMake rejects them).
