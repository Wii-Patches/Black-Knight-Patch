"""Classic Controller feature: turns a Classic Controller into the Wii Remote + Nunchuk the game
expects (sample hook), and adds the sword swing / kick it asked for (pad-state hook); the probe hook makes the game see a
Nunchuk (and polls the GameCube port when that feature is installed)."""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
sys.path.insert(0, HERE)
import gcbuild
from layout import CC_BASE, CC_END
from ops import Feature

USA_DOL = None


def build(region, dol):
    gcbuild.USA_DOL = USA_DOL
    ops = gcbuild.hooks(region, dol, CC_BASE, CC_END, ["SAMPLE", "OUT", "PROBE"])
    return Feature("cc", "Classic Controller", region, ops)
