# Zach Jake Menu

A custom home menu for a Nintendo DSi XL, built by Pouya and his brother Aryan.

Read `REDESIGN-SPEC.md` before doing any work. It explains the project, which files to keep, the new look, and the order of work.

Quick rules:

- Build with `docker run --rm -v "$PWD":/w -w /w devkitpro/devkitarm make`. Test in the melonDS emulator.
- The approved look is `prototype/index.html`. Match it.
- Animation timings are in `docs/feel.md`. Follow them.
- Do not break game launching or return-to-menu (`source/launch.cpp`, `source/nds_loader_arm9.c`, `bootloader/`, `bootstub/`).
- No piracy: never download commercial games or Nintendo system files.
- Code style: plain explicit loops, readable names, step-by-step comments, few files, no dead code.
- Talk to the owners in plain words, short version first, casual, no buzzwords.
- Stay inside this folder. Other folders in `~/swe` are unrelated projects.
