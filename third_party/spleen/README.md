<!--
File      : third_party/spleen/README.md
Usage     : Provenance of the vendored console font.
Copyright : Copyright (c) 2026 ChickenOS Project.
SPDX-License-Identifier: Apache-2.0
-->
# Spleen 8x16

- Upstream: https://github.com/fcambus/spleen
- Version: 2.3.0, commit `90c18a980b5ceec5522a7b803e14b45753e1acc3` (2026-12-23)
- License: BSD 2-Clause, Copyright (c) 2018-2026 Frederic Cambus (see `LICENSE`)

`spleen-8x16.bdf` and `LICENSE` are unmodified. `scripts/bdf2font.py` turns
ASCII 32-126 into `src/graphics/font.cpp`; run `make font` after an update.

Binary releases must include the license text, so the ISO carries a copy as
`/boot/SPLEEN-LICENSE`.
