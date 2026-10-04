"""Where the hook trampolines live in the injected low-memory section.

Every patch is a set of hooks: one instruction in the game is replaced by a
branch to a small self-contained routine that runs the displaced instruction
and branches back.  A Gecko code handler stores those routines itself (C2
codes); the patched DOL and the Riivolution patch need somewhere to put them,
so the patcher adds one text section at CAVE_BASE.

0x80001800-0x80003000 is the Wii's boot-time scratch area, which the game itself
never touches (the DOL's first section starts at 0x80004000).  The first 0x20
bytes are skipped: the word at 0x80001800 is overwritten by the OS early on.
Each feature gets a fixed window so the patches can be combined freely.
"""
CAVE_BASE = 0x80001820
CAVE_LIMIT = 0x80003000

CC_BASE = 0x80001820          # the pad bridge's hook trampolines (the GameCube feature adds none: it is one flag)
CC_END = 0x80003000
GC_BASE = CC_BASE
GC_END = CC_BASE

# The pad bridge's variables.  Zeroed padding at the same address in both releases
# (both releases have the same zero padding there); it belongs to no hook, so the Gecko,
# Riivolution and patched-DOL forms all find it in the same place.
STATE = 0x80005900
STATE_END = 0x80005A00

WINDOWS = {'cc': (CC_BASE, CC_END), 'gc': (GC_BASE, GC_END)}
