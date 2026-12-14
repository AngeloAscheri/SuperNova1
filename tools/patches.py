"""Hand-written replacements for single guest instructions, keyed by guest address (gen.py applies them while lifting).

Super Mario Galaxy (main build id 0B4724E22D51A00B) and Super Mario Galaxy 2 (C3225B609AD4F3BA), both v131072, main at
MAIN_BASE (runtime/rt.h). The two games' addresses overlap: each game's generator run picks its own table.

Each entry maps an address to a function (gen, address) -> C statement that runs in place of that instruction. Any
change here changes GAMELIB_ID (Makefile): every player's game code is rebuilt after updating.
"""

PATCHES = {}
VARIANTS = {}
