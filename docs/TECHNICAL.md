# How the Black Knight patch works

The game wants a **Wii Remote with a Nunchuk**. It has no GameCube or Classic Controller support, so the patch
lies to the game's Wii Remote library (KPAD): it writes the pad into KPAD's own sample ring as if a Wii Remote
with a Nunchuk had reported it, and adds the swing signals the game would otherwise read from the motion sensors.

```
GC pad ──SI hardware──> INBUFH/INBUFL ──[sample hook]──> KPAD sample ring ──> game (Wii Remote + Nunchuk)
Classic Controller ─────── real KPAD sample ──[sample hook]──┘
                                                  └──> [out hook] swing / kick flags in the game's pad state
```

## Hooks

Each hook replaces one instruction with a branch to a trampoline in the injected section (`0x80001820`-`0x80003000`,
free boot-time scratch memory the game never touches). The trampoline saves the volatile registers, calls a C
routine (`src/gcpad/gcpad.c`), restores them, runs the displaced instruction and branches back.

| Hook | Where | Job |
|------|-------|-----|
| `PROBE` | `WPADProbe` entry | Starts the Serial Interface polling for port 1, and reports a Nunchuk on channel 0 while a GameCube pad (or a Classic Controller) is attached, so the game sees a controller with no Wii Remote at all |
| `SAMPLE` | `KPADiRead`, the "samples queued?" test | Writes the pad into the sample ring as a Wii Remote + Nunchuk sample; turns a real Classic Controller sample into the same |
| `OUT` | the game's per-pad state routine, before it stores its button and swing words | Adds the sword swing and the kick flags |

Addresses are never hard-coded: `src/anchors.py` finds each one in the USA `main.dol` and carries it to the other
releases by a masked instruction-window search (branch displacements and address halves ignored) that must match
exactly once. `src/gcbuild.py` then compiles every hook per release with those addresses as `-D` macros.

## Reading the GameCube pad

The game links the `si::` library but never `PAD`, so nothing polls the pad. `PROBE` drives the hardware auto-poller
itself, using the Wii SI base `0xCD006400`, not the GameCube one (Dolphin mirrors `0xCC`, real hardware does not):

1. write the poll command `0x00400300` into port 1's `OUTBUF`;
2. write `SISR` with the error nibbles plus bit 31, which latches `OUTBUF`;
3. enable polling for the port in `SIPOLL` and in the SDK's shadow copy, which `SISetXY` rewrites every retrace;
4. probe an empty port at most every 0.25 s, copy a persistent `NOREP` into the SDK's device-type cache so a
   replugged pad is found again, and un-wedge `si::`'s global busy flag if a pad is pulled mid-transfer.

The technique is the Barrel Blast Patch's, which was tested on a console.

## The sample

KPAD keeps the samples WPAD delivered in a ring of `0x38`-byte slots (16 in its state, more behind a pointer at
`+0x4BC`). KPAD wants at least two queued to do anything, so with no Wii Remote the hook tops the ring up to two
every frame; the older one carries the previous frame's buttons so press and release edges still land in the
newest entry. A sample is made a Wii Remote + Nunchuk sample with: extension `1` at `+0x28`, no error at `+0x29`,
the Nunchuk stick at `+0x30/+0x31` (about +-71 at full travel) and data format `4` at `+0x36`. Buttons go in
the first halfword; Nunchuk Z and C ride in the same word.

A real Wii Remote always wins: its samples are only edited when they carry no extension (the pad becomes its
Nunchuk) or a Classic Controller (which becomes the Nunchuk).

## Swings

The game detects a sword swing from the Wii Remote's accelerometer and a kick from the Nunchuk's. The `OUT` hook
runs after KPAD's result has been turned into the game's own button words and ORs the swing bits (left, right,
up, down, kick) into the two flag words for `SWING_FRAMES` (4) frames per press, as a flick would. The direction
follows the stick; with the stick centred swings alternate left and right.

## Memory

| Range | Use |
|-------|-----|
| `0x80001820`-`0x80003000` | hook trampolines (a Gecko code handler lives at `0x80001800`: turn the loader's own cheat/hook options off for a patched disc) |
| `0x80005900`-`0x80005A00` | the patch's variables: zeroed padding inside the DOL, the same in every release |

The GameCube feature is one flag in that state area (`gc_on`): the hooks are shared, so "Classic Controller only"
never touches the Serial Interface.

## Testing

`tools/verify.py` checks every region against its retail `main.dol` (sites hold the retail bytes, the patched file
branches into the trampolines and back, nothing else changed). `dev/` holds the Dolphin harness: a throwaway user
folder, controller input through Dolphin's pipe device, the game's state read back over the GDB stub.
Dolphin accepts things real hardware does not (SI base, software writes to the response registers), so the
final word is a real console.
