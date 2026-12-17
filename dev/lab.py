"""Interactive lab: a long-lived Dolphin you drive with small commands.

    python3 dev/lab.py start <image> [--gecko DIR] [--gc] [--wii nunchuk|classic|none]   (background server)
    python3 dev/lab.py do 'python code'     # runs in the server; helpers: wii, gc, shot(name), poke, peek, pad()
    python3 dev/lab.py stop

The server keeps one Dolphin (private user folder per run, Wii saves persisted in <keep>/nand) so
a script can walk the menus once and then reuse the same save for later runs.
"""

import glob
import io
import os
import shutil
import socket
import struct
import sys
import time
import traceback
import contextlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
PORT = int(os.environ.get("LAB_PORT", "7788"))
KEEP = os.environ.get("LAB_KEEP", os.path.expanduser("~/sbk-work/keep"))
OUTDIR = os.environ.get("LAB_OUT", os.path.expanduser("~/sbk-work/shots"))
STATE = 0x80005900


def serve(image, gecko_ini, gc, wii, region):
    from dolphin import Dolphin
    import dolphin as D

    user = os.environ.get("DOLPHIN_USER") or os.path.expanduser("~/sbk-work/du")
    d = Dolphin(
        image,
        user=user,
        gc=gc,
        wiimote=None if wii == "none-off" else wii,
        video="Metal",
        video_dump=True,
        region=region,
    )
    # restore persisted saves after the config is written
    orig_write = D.write_config

    def write_config(user_, gc_, wii_, vd):
        orig_write(user_, gc_, wii_, vd)
        if gecko_ini:
            os.makedirs(os.path.join(user_, "GameSettings"), exist_ok=True)
            txt = open(gecko_ini).read()
            names = [l for l in txt.splitlines() if l.startswith("$")]
            open(os.path.join(user_, "GameSettings", region + ".ini"), "w").write(
                txt + "[Gecko_Enabled]\n" + "\n".join(names) + "\n"
            )
        nand = os.path.join(KEEP, "nand")
        if os.path.isdir(nand):
            shutil.copytree(nand, os.path.join(user_, "Wii"), dirs_exist_ok=True)

    D.write_config = write_config
    os.makedirs(OUTDIR, exist_ok=True)
    d.__enter__()
    n = [0]

    def shot(name="s"):
        time.sleep(0.8)
        fr = sorted(
            glob.glob(os.path.join(user, "Dump", "Frames", "**", "*.png"), recursive=True), key=os.path.getmtime
        )
        if len(fr) > 2:
            dst = os.path.join(OUTDIR, "%03d_%s.png" % (n[0], name))
            shutil.copy(fr[-3], dst)
            n[0] += 1
            return dst

    def save_nand():
        os.makedirs(KEEP, exist_ok=True)
        shutil.rmtree(os.path.join(KEEP, "nand"), ignore_errors=True)
        shutil.copytree(os.path.join(user, "Wii"), os.path.join(KEEP, "nand"))

    def peek(a, n_):
        return d.peek(a, n_)

    def poke(a, data):
        if isinstance(data, int):
            data = struct.pack(">I", data)
        d.poke(a, data)

    def u32(a):
        return struct.unpack(">I", peek(a, 4))[0]

    def pad():
        """the game's pad state record for channel 0 (hold, ?, trig, rel, swing, nswing) as words"""
        p = u32(STATE + 0x3C)
        return [hex(x) for x in struct.unpack(">24I", peek(p, 96))] if p else None

    def goto_stage(pipe=None):
        """title -> Continue -> story intro -> first stage (Reach the Misty Lake), through a pipe pad
        (default: the Wii Remote's)"""
        pipe = pipe or d.wii
        for i in range(30):
            pipe.press("A", "B")
            time.sleep(0.5)
            pipe.release("A", "B")
            time.sleep(1.5)
        for i in range(8):
            time.sleep(4)
            pipe.tap("START", 0.3)
            time.sleep(1.2)

    BTN = dict(
        A=0x01000000,
        B=0x02000000,
        X=0x04000000,
        Y=0x08000000,
        S=0x10000000,
        Z=0x00100000,
        L=0x00400000,
        R=0x00200000,
        U=0x00080000,
        D=0x00040000,
        LT=0x00010000,
        RT=0x00020000,
    )

    def fd(*names, stick=(0, 0), cst=(0, 0), lt=0, rt=0):
        """feed a GameCube pad state (DEBUG_FEED builds): fd('A','X', stick=(1,0))"""
        h = 0x00808080
        for n in names:
            h |= BTN[n]
        h = (h & ~0xFFFF) | (int(128 + 127 * stick[0]) << 8) | int(128 + 127 * stick[1])
        l = (int(128 + 127 * cst[0]) << 24) | (int(128 + 127 * cst[1]) << 16) | (int(lt) << 8) | int(rt)
        poke(STATE + 0x20, struct.pack(">II", h, l))

    def inject(prebuilt=os.path.expanduser("~/sbk-work/pre_dbg"), region=region, feats=("cc", "gc")):
        """write the patch straight into the running game (trampolines first, then the branches):
        the Gecko code area is too small for these hooks, and rebuilding a disc takes minutes"""
        os.environ["SBK_PREBUILT"] = prebuilt
        import importlib
        import features as F

        importlib.reload(F)
        sites, cave = [], []
        for name in feats:
            for a, data in F.load(name, region).writes():
                (cave if 0x80001820 <= a < 0x80003000 else sites).append((a, data))
        for a, data in cave + sites:
            poke(a, data)
        return len(cave), len(sites)

    def goto_stage_gc():
        """the same walk to the first stage with the (fed) GameCube pad"""
        for i in range(14):
            fd("A", "B")
            time.sleep(0.5)
            fd()
            time.sleep(1.5)
        for i in range(8):
            time.sleep(4)
            fd("S")
            time.sleep(0.3)
            fd()
            time.sleep(1.2)

    def acc():
        """(btn, sw, nsw) accumulated by the debug hook since the last clear; clears them"""
        r = struct.unpack(">3I", peek(STATE + 0x44, 12))
        poke(STATE + 0x44, bytes(12))
        return [hex(x) for x in r]

    env = dict(
        goto_stage_gc=goto_stage_gc,
        inject=inject,
        fd=fd,
        goto_stage=goto_stage,
        acc=acc,
        d=d,
        wii=d.wii,
        gc=d.gc,
        shot=shot,
        peek=peek,
        poke=poke,
        u32=u32,
        pad=pad,
        save_nand=save_nand,
        time=time,
        struct=struct,
        STATE=STATE,
        os=os,
    )
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("127.0.0.1", PORT))
    s.listen(1)
    while True:
        c, _ = s.accept()
        code = b""
        while not code.endswith(b"\0"):
            ch = c.recv(65536)
            if not ch:
                break
            code += ch
        code = code.rstrip(b"\0").decode()
        if code == "__stop__":
            c.sendall(b"bye")
            c.close()
            break
        buf = io.StringIO()
        try:
            with contextlib.redirect_stdout(buf):
                try:
                    r = eval(code, env)
                    if r is not None:
                        print(r)
                except SyntaxError:
                    exec(code, env)
        except Exception:
            buf.write(traceback.format_exc())
        c.sendall(buf.getvalue().encode() or b"ok")
        c.close()
    d.__exit__()


def client(code):
    s = socket.create_connection(("127.0.0.1", PORT), timeout=600)
    s.sendall(code.encode() + b"\0")
    out = b""
    while True:
        ch = s.recv(65536)
        if not ch:
            break
        out += ch
    print(out.decode())


if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "start":
        import argparse

        ap = argparse.ArgumentParser()
        ap.add_argument("image")
        ap.add_argument("--gecko")
        ap.add_argument("--gc", action="store_true")
        ap.add_argument("--wii", default="nunchuk")
        ap.add_argument("--region", default="RENE8P")
        a = ap.parse_args(sys.argv[2:])
        serve(os.path.abspath(a.image), a.gecko, a.gc, a.wii, a.region)
    elif cmd == "do":
        client(sys.argv[2])
    elif cmd == "stop":
        client("__stop__")
