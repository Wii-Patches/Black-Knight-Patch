"""Compile the pad bridge (src/gcpad/) into hook bodies for one release.

Each hook is a small C routine behind an assembly entry stub, compiled once per hook per
release with that release's addresses as -D macros (found by src/anchors.py, never
hard-coded).  Needs devkitPPC; end users get the prebuilt JSON.
"""
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
sys.path.insert(0, HERE)
import anchors
from layout import STATE, STATE_END
from ops import Hook

DEVKIT = os.environ.get('DEVKITPPC', '/opt/devkitpro/devkitPPC')
GCC = DEVKIT + '/bin/powerpc-eabi-'
USA_DOL = None                                # set by gen_prebuilt: the USA main.dol is the reference

# the instruction each hook displaces (identical code in every release)
DISPLACED = {'SAMPLE': 0x881A013B,            # lbz r0,0x13b(r26)      KPADiRead, samples-queued test
             'PROBE': 0x9421FFF0,             # stwu r1,-16(r1)        WPADProbe entry
             'OUT': 0x809A0000}               # lwz r4,0(r26)          pad state routine, before it stores

DEBUG_FEED = bool(os.environ.get('SBK_DEBUG_FEED'))

NOTES = {'SAMPLE': 'KPADiRead: write a pad (or a Classic Controller) into KPAD\'s sample ring as a Wii Remote + Nunchuk',
         'PROBE': 'WPADProbe: report a Nunchuk on channel 0 for a pad or a Classic Controller; poll the GameCube port',
         'OUT': 'pad state: add the sword swing and the kick the pad asked for'}


def compile_hook(name, defs, extra=()):
    src = os.path.join(HERE, 'gcpad')
    tmp = tempfile.mkdtemp(prefix='gcpad')
    d = ['-D%s=%s' % kv for kv in defs.items()] + ['-DHOOK_' + name] + list(extra)
    if DEBUG_FEED:
        d.append('-DDEBUG_FEED')
    cflags = ['-O2', '-fno-unroll-loops', '-mbig-endian', '-msoft-float', '-msdata=none', '-ffreestanding',
              '-fno-pic', '-fno-asynchronous-unwind-tables', '-fno-stack-protector', '-nostdlib', '-Wall',
              '-Werror', '-I' + src]
    subprocess.check_call([GCC + 'gcc'] + cflags + d + ['-c', src + '/gcpad.c', '-o', tmp + '/g.o'])
    subprocess.check_call([GCC + 'gcc', '-mbig-endian', '-c', '-x', 'assembler-with-cpp'] + d +
                          [src + '/hooks.S', '-o', tmp + '/h.o'])
    subprocess.check_call([GCC + 'ld', '-T', src + '/link.ld', '-o', tmp + '/b.elf', tmp + '/h.o', tmp + '/g.o'])
    subprocess.check_call([GCC + 'objcopy', '-O', 'binary', tmp + '/b.elf', tmp + '/b.bin'])
    b = open(tmp + '/b.bin', 'rb').read()
    return list(struct.unpack('>%dI' % (len(b) // 4), b))


def resolve(region, dol):
    ref = USA_DOL if region != 'RENE8P' else dol
    a = anchors.resolve(ref, dol)
    if dol.read(STATE, STATE_END - STATE) != bytes(STATE_END - STATE):
        raise SystemExit('%s: the state area at 0x%08X is not zero padding' % (region, STATE))
    defs = {
        'STATE': '0x%08Xu' % STATE,
        'SI_TYPES': '0x%08Xu' % a['SiTypes'],
        'SI_BUSY': '0x%08Xu' % a['SiBusy'],
        'SI_SHADOW': '0x%08Xu' % a['SiShadow'],
        'FN_SIGETTYPE': '0x%08Xu' % a['SIGetType'],
        'FN_OSDISABLE': '0x%08Xu' % a['OSDisableInterrupts'],
        'FN_OSRESTORE': '0x%08Xu' % a['OSRestoreInterrupts'],
        'WPAD_TBL': '0x%08Xu' % a['WpadTbl'],
    }
    return a, defs


def hooks(region, dol, base, end, which):
    """Hook ops for the named hooks, parked in the window [base, end)."""
    a, defs = resolve(region, dol)
    site_of = {'SAMPLE': a['SampleSite'], 'PROBE': a['WPADProbe'], 'OUT': a['OutSite']}
    ops, cur = [], base
    for name in which:
        site = site_of[name]
        orig = struct.unpack('>I', dol.read(site, 4))[0]
        if orig != DISPLACED[name]:
            raise SystemExit('%s: %s site 0x%08X holds 0x%08X, expected 0x%08X' % (region, name, site, orig, DISPLACED[name]))
        w = compile_hook(name, defs)
        assert w[-1] == 0x60000000
        w[-1] = 0                                 # the slot the installer turns into the branch back
        ops.append(Hook(site, orig, w, cur, note=NOTES[name]))
        cur += (len(w) * 4 + 15) & ~15
    if cur > end:
        raise SystemExit('code overflows its window: 0x%X > 0x%X' % (cur, end))
    return ops
