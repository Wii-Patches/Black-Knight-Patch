"""GameCube controller feature: one flag the Classic Controller feature's hooks look at.

The hooks themselves (src/gcpad/) are shared: the probe hook polls port 1 and the sample hook turns the
pad into Nunchuk samples only when this feature's flag is set, so "Classic Controller only" never
touches the Serial Interface.  Installing this feature therefore also installs that one (see
tools/patcher.py).
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
from layout import STATE
from ops import Feature, Patch

USA_DOL = None


def build(region, dol):
    # struct st { u32 probe_tb; u32 busy_tb; u8 norep, ours, gc_on, pad; ... }: the word at STATE+8
    if dol.read(STATE + 8, 4) != bytes(4):
        raise SystemExit("%s: the state area at 0x%08X is not zero padding" % (region, STATE))
    ops = [Patch(STATE + 8, bytes([0, 0, 1, 0]), bytes(4), note="GameCube controller: switch on port 1 polling")]
    return Feature("gc", "GameCube controller", region, ops)
