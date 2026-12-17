"""The three retail releases of Sonic and the Black Knight and where their pieces moved.

All three are disc version 0 and share one compiled program; every address the patches
use is carried over from the USA release by a masked signature search (see
src/anchors.py).
"""

REGIONS = {
    "RENE8P": dict(label="Sonic and the Black Knight (USA)", short="USA", version=0),
    "RENP8P": dict(label="Sonic and the Black Knight (Europe)", short="Europe", version=0),
    "RENJ8P": dict(label="Sonic to Ankoku no Kishi (Japan)", short="Japan", version=0),
}

# retail DOL sizes, to give a clear error on someone else's modified dump
DOL_SIZES = {"RENE8P": 7569568, "RENP8P": 7569376, "RENJ8P": 7569760}
