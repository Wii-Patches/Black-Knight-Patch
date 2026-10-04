#!/bin/zsh
# Build the debug (pad fed through memory) Gecko ini for a region: dev/dbgini.sh RENE8P
cd "${0:a:h}/.."
SBK_DEBUG_FEED=1 SBK_PREBUILT=$HOME/sbk-work/pre_dbg SBK_DOLS=$HOME/sbk-work/dols python3 tools/gen_prebuilt.py > /dev/null || exit 1
SBK_PREBUILT=$HOME/sbk-work/pre_dbg python3 -c "
import sys,os
sys.path.insert(0,'tools')
import build
open(os.path.expanduser('~/sbk-work/${1:-RENE8P}_dbg.ini'),'w').write(build.gecko_ini('${1:-RENE8P}'))"
