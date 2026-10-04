/* GameCube controller (port 1) and Classic Controller -> Wii Remote + Nunchuk bridge for
 * Sonic and the Black Knight.
 *
 * The game wants a Wii Remote with a Nunchuk: the Nunchuk stick moves Sonic, the Wii Remote's
 * buttons and the Nunchuk's Z and C do the rest, and swinging either one attacks.  It has no
 * Classic Controller or GameCube support at all.  Everything here therefore turns a pad into the
 * pieces of that scheme the game reads:
 *
 *   gc_poll    KPADiRead entry / WPADProbe entry: drives the Serial Interface's own
 *              auto-polling for port 1 (the approach is Barrel Blast Patch's, tested on a console
 *              there).  The game links the SI library but never the PAD library, so nothing polls.
 *   gc_sample  KPADiRead, just before the "samples queued?" test: writes the pad (or a real
 *              Classic Controller) into KPAD's sample ring as a Wii Remote + Nunchuk sample.
 *   gc_probe   WPADProbe entry: reports a Nunchuk on channel 0 while a pad is plugged in, so the
 *              game believes a controller is connected even with no Wii Remote at all.
 *   gc_out     the game's per-pad state routine, once KPAD's result has been turned into the
 *              game's own button words: adds the sword swing and the kick, which the game
 *              detects from the remote's and the Nunchuk's accelerometers.
 *
 * Addresses come in as -D macros, resolved per release by src/anchors.py.
 */
typedef unsigned int u32;
typedef signed int s32;
typedef unsigned short u16;
typedef signed short s16;
typedef unsigned char u8;
typedef signed char s8;

#include "swing.h"

#define R32(a) (*(volatile u32 *)(a))
#define SI_OUT0   (0xCD006400u)
#define SI_IN0H   (0xCD006404u)
#define SI_IN0L   (0xCD006408u)
#define SI_POLL   (0xCD006430u)
#define SI_COMCSR (0xCD006434u)
#define SI_SR     (0xCD006438u)

struct st {
    u32 probe_tb;   /* last SIGetType */
    u32 busy_tb;    /* when si:: was first seen busy (0 = idle) */
    u8 norep;       /* consecutive frames with NOREP on port 1 */
    u8 ours;        /* the last KPAD sample on channel 0 was ours */
    u8 gc_on;       /* the GameCube controller feature is installed (set by a patch, not by code) */
    u8 pad0;
    u32 prev_btn;   /* Wii Remote buttons of the previous frame's sample */
    u8 sw_t;        /* frames of sword swing flags still to send */
    u8 nsw_t;       /* ... of kick flags */
    u8 sw_prev;     /* last frame's requests (edge detection) */
    u8 nsw_prev;
    u8 alt;         /* alternates left / right sword swings */
    u8 req_sw;      /* what the sample hook last saw: sword, kick, stick */
    u8 req_kick;
    s8 req_sx, req_sy;
    u8 sw_bit;      /* the swing flag being sent for the sword / the kick */
    u8 nsw_bit;
    u8 pad1[5];
    u32 feed_h, feed_l;   /* test builds: the pad's response, written by a debugger (DEBUG_FEED) */
    u32 vbtn;       /* extra bits for the game's own button word */
    u32 res;
    u32 dbg_sw;     /* test builds: forced values */
    u32 dbg_nsw;
    u32 dbg_vbtn;
    u32 pad_ptr;    /* the game's pad state record, for debuggers */
    u32 frames;     /* pad states built, for debuggers */
    u32 acc_btn, acc_sw, acc_nsw;   /* test builds: every bit the game has produced since cleared */
    u32 calls, last_cnt, last_idx, path;   /* test builds: what the sample hook saw */
};
_Static_assert(__builtin_offsetof(struct st, feed_h) == 0x20, "feed_h must sit at STATE+0x20");
_Static_assert(__builtin_offsetof(struct st, dbg_sw) == 0x30, "dbg_sw must sit at STATE+0x30");
_Static_assert(__builtin_offsetof(struct st, acc_btn) == 0x44, "acc_btn must sit at STATE+0x44");
#define ST ((volatile struct st *)STATE)

static inline u32 tb(void)
{
    u32 t;
    __asm__ volatile("mftb %0" : "=r"(t));
    return t;
}

/* a valid, error-free pad response on port 1 */
static inline int gc_in(u32 *h, u32 *l)
{
#ifdef DEBUG_FEED
    /* test builds: the pad's response is written to STATE+0x20/0x24 by a debugger */
    if (!R32(STATE + 0x20))
        return 0;
    *h = R32(STATE + 0x20);
    *l = R32(STATE + 0x24);
    return 1;
#else
    u32 v = R32(SI_IN0H);
    if ((v & 0x80000000u) || !(v & 0x00800000u))
        return 0;
    *h = v;
    *l = R32(SI_IN0L);
    return 1;
#endif
}

#if defined(HOOK_PROBE)
static void do_poll(void)
{
    volatile u32 *types = (volatile u32 *)SI_TYPES;
    u32 type, sisr, mask, poll;
    int confirmed;
    s32 busy;

    /* probe the port until a standard pad answers, at most every 0.25 s:
     * probing every frame collided with the pad's own polling on hardware */
    type = types[0];
    confirmed = !(type & 0x80) && (type & 0x18000000u) == 0x08000000u;
    if (!confirmed) {
        u32 now = tb();
        if (now - ST->probe_tb >= 15187500u) {
            ST->probe_tb = now;
            ((u32 (*)(u32))FN_SIGETTYPE)(0);
        }
    }

    /* an unplugged pad latches NOREP; si:: never reads it (no PAD library),
     * so copy a persistent one into the type cache ourselves, which makes
     * SIGetType probe the port again once a pad is plugged back in */
    sisr = R32(SI_SR);
    if (sisr & 0x08000000u) {
        if (ST->norep < 10)
            ST->norep++;
        else
            types[0] = 8;
    } else {
        ST->norep = 0;
    }

    R32(SI_OUT0) = 0x00400300u;                    /* poll command */
    R32(SI_SR) = (sisr & 0x0F0F0F0Fu) | 0x80000000u; /* ack errors, latch OUT */

    type = types[0];
    confirmed = !(type & 0x80) && (type & 0x18000000u) == 0x08000000u;
    mask = confirmed ? 0x88u : 0;                  /* EN0 + VBCPY0 */
    poll = R32(SI_POLL) & ~0xFFu;
    if (!(poll & 0xFF00u))
        poll |= 0x0100u;
    R32(SI_POLL) = poll | mask;
    /* si:: rewrites SIPOLL from its own shadow on every retrace */
    R32(SI_SHADOW) = (R32(SI_SHADOW) & ~0xFFu) | mask;

    /* a pad unplugged mid-transfer leaves si::'s global busy flag wedged
     * (nothing times it out); force it idle after a second */
    busy = (s32)R32(SI_BUSY);
    if (busy == -1) {
        ST->busy_tb = 0;
    } else {
        u32 now = tb();
        if (ST->busy_tb == 0) {
            ST->busy_tb = now | 1;
        } else if (now - ST->busy_tb >= 60750000u) {
            u32 lvl = ((u32 (*)(void))FN_OSDISABLE)();
            R32(SI_BUSY) = (u32)-1;
            R32(SI_COMCSR) = 0x80000000u;
            ((void (*)(u32))FN_OSRESTORE)(lvl);
            ST->busy_tb = 0;
        }
    }
}
#endif

#if defined(HOOK_SAMPLE) || defined(HOOK_OUT)
/* Wii Remote buttons as KPAD reports them */
#define WM_LEFT  0x0001
#define WM_RIGHT 0x0002
#define WM_DOWN  0x0004
#define WM_UP    0x0008
#define WM_PLUS  0x0010
#define WM_2     0x0100
#define WM_1     0x0200
#define WM_B     0x0400
#define WM_A     0x0800
#define WM_MINUS 0x1000
#define WM_Z     0x2000          /* Nunchuk Z, in the same word */
#define WM_C     0x4000          /* Nunchuk C */
#define WM_HOME  0x8000

/* what the user is doing, independent of which pad it came from */
struct vin {
    u32 btn;        /* WM_* bits, Nunchuk Z and C included */
    s32 sx, sy;     /* Nunchuk stick, -71..71 */
    u32 swing;      /* sword */
    u32 kick;       /* Nunchuk swing */
};

/* Classic Controller buttons as WPAD reports them */
#define CL_UP    0x0001
#define CL_LEFT  0x0002
#define CL_ZR    0x0004
#define CL_X     0x0008
#define CL_A     0x0010
#define CL_Y     0x0020
#define CL_B     0x0040
#define CL_ZL    0x0080
#define CL_R     0x0200
#define CL_PLUS  0x0400
#define CL_HOME  0x0800
#define CL_MINUS 0x1000
#define CL_L     0x2000
#define CL_DOWN  0x4000
#define CL_RIGHT 0x8000
#endif

#if defined(HOOK_SAMPLE)
/* KPAD keeps the samples WPAD delivered in a ring: 16 slots of 0x38 bytes inside its state
 * (+0x13C) and, if the game gave it more room, a second run of slots at *(k+0x4BC) (count at
 * +0x4C0 -- the ring is that many slots longer than 16).  +0x13A is where the next sample goes,
 * +0x13B how many are queued. */
#define SLOT 0x38
#define RING_INLINE 16

static inline u8 *slot(u8 *k, u32 i)
{
    if (i < RING_INLINE)
        return k + 0x13C + i * SLOT;
    return *(u8 **)(k + 0x4BC) + (i - RING_INLINE) * SLOT;
}

static inline u32 ring_len(u8 *k)
{
    return *(u32 *)(k + 0x4C0) + RING_INLINE;
}

static inline s32 clamp71(s32 v)
{
    return v > 71 ? 71 : v < -71 ? -71 : v;
}

/* a GameCube stick byte (centre 128, about +-100 at full travel) as a Nunchuk stick value (+-71 is
 * full travel for this game) */
static inline s32 gc_axis(u32 raw)
{
    return clamp71((((s32)(raw & 0xFF) - 128) * 71) / 100);
}

/* a Classic Controller stick (about +-308 at full travel) the same way */
static inline s32 cl_axis(s32 v)
{
    return clamp71((v * 71) / 308);
}

#include "mapping.h"

/* write `v` into a sample as a Wii Remote + Nunchuk sample.  `buttons` replaces the Wii Remote
 * button word (the remote's own bits are merged in by the caller). */
static __attribute__((noinline)) void fill_nunchuk(u8 *s, u32 buttons, s32 sx, s32 sy)
{
    *(u16 *)(s + 0x00) = (u16)buttons;
    s[0x28] = 1;                             /* extension: Nunchuk */
    s[0x29] = 0;                             /* no extension error */
    s[0x30] = (u8)(s8)sx;                    /* stick x */
    s[0x31] = (u8)(s8)sy;                    /* stick y */
    s[0x36] = 4;                             /* data format: buttons + accelerometer + extension */
}

/* one fresh sample at ring slot i */
static __attribute__((noinline)) void put_sample(u8 *k, u32 i, u32 buttons, s32 sx, s32 sy)
{
    u32 *p = (u32 *)slot(k, i);
    u32 n;

    for (n = 0; n < SLOT / 4; n++)
        p[n] = 0;
    fill_nunchuk((u8 *)p, buttons, sx, sy);
}

/* publish what the sample hook worked out to the OUT hook */
static __attribute__((noinline)) void publish(const struct vin *v)
{
    ST->req_sw = v->swing != 0;
    ST->req_kick = v->kick != 0;
    ST->req_sx = (s8)v->sx;
    ST->req_sy = (s8)v->sy;
}

static __attribute__((noinline)) void gc_sample_locked(u8 *k, u32 chan, u32 h, u32 l, int have_gc)
{
    struct vin v;
    u32 i, idx, cnt, len;

    len = ring_len(k);
    idx = k[0x13A];
    if (idx >= len)
        idx = 0;
    cnt = k[0x13B];
#ifdef DEBUG_FEED
    ST->calls++;
    ST->last_cnt = cnt;
    ST->last_idx = idx;
    ST->path = 0;
#endif

    if (cnt <= 1) {
        /* KPAD leaves the last sample it handled in the ring and wants at least two to do anything,
         * so a pad on its own has to top the ring up to two every frame: no sample queued (no
         * Wii Remote, dev type 0xFD), or just our own previous one showing through */
        u8 *blk = *(u8 **)(WPAD_TBL + chan * 4);
        if (!have_gc || *(s32 *)(blk + 0x8BC) != -1) {      /* a Wii Remote is connected: it supplies the samples */
#ifdef DEBUG_FEED
            ST->path = 1 + (have_gc ? 2 : 0);
#endif
            goto real;
        }
        gc_map(&v, h, l);
        if (cnt == 0) {
            put_sample(k, idx, ST->prev_btn, v.sx, v.sy);
            idx = (idx + 1) % len;
        }
        /* the older sample carries the previous frame's buttons so press and release edges still
         * land in the newest entry */
        put_sample(k, idx, v.btn, v.sx, v.sy);
        k[0x13A] = (idx + 1) % len;
        k[0x13B] = 2;
        ST->prev_btn = v.btn;
        ST->ours = 1;
        publish(&v);
        return;
    }

real:
    /* real samples queued */
    ST->ours = 0;
    if (cnt > len)
        cnt = len;
    for (i = 0; i < cnt; i++) {
        u8 *s = slot(k, (idx + len - cnt + i) % len);
        u32 ext = s[0x28];
        if (ext == 2 && s[0x29] == 0) {
            /* a real Classic Controller: becomes the Nunchuk the game wants */
            cl_map(&v, s);
            fill_nunchuk(s, (*(u16 *)s & 0x1F1F & ~(WM_HOME | WM_PLUS | WM_MINUS)) | v.btn, v.sx, v.sy);
            if (i == cnt - 1)
                publish(&v);
        } else if ((ext == 0 || ext == 0xFD) && have_gc) {
            /* a bare Wii Remote: the pad becomes its Nunchuk */
            gc_map(&v, h, l);
            fill_nunchuk(s, *(u16 *)s | v.btn, v.sx, v.sy);
            if (i == cnt - 1)
                publish(&v);
        }
    }
}

void gc_sample(u8 *k, u32 chan)
{
    u32 h = 0, l = 0, lvl;
    int have_gc;

    if (chan)
        return;
    have_gc = ST->gc_on && gc_in(&h, &l);
    lvl = ((u32 (*)(void))FN_OSDISABLE)();
    gc_sample_locked(k, chan, h, l, have_gc);
    ((void (*)(u32))FN_OSRESTORE)(lvl);
}
#endif

#if defined(HOOK_PROBE)
/* WPADProbe(chan, &type): report a Nunchuk on channel 0 while a pad is plugged in, unless the
 * channel already has a real extension */
u32 gc_probe(u32 chan, u32 *type)
{
    u32 h, l;
    u8 *blk;
    u32 t;
    s32 status;

    if (chan)
        return 0;
    blk = *(u8 **)(WPAD_TBL + chan * 4);
    t = blk[0x8C1];
    status = *(s32 *)(blk + 0x8BC);
    if (status != -1 && t == 2) {
        /* a real Classic Controller: the sample hook turns it into a Nunchuk, so say so here too */
        if (type)
            *type = 1;
        return 1;
    }
    if (!ST->gc_on)
        return 0;
    do_poll();                      /* the game may probe before it ever reads a sample */
    if (!gc_in(&h, &l))
        return 0;
    if (status != -1 && t == 1)
        return 0;
    if (type)
        *type = 1;
    return 1;
}
#endif

#if defined(HOOK_OUT)
/* PadState(...): r31 = the game's button word, 0xC(r1) / 8(r1) the swing flags, about to be stored */
u32 gc_out(u32 chan, u32 btn, u32 *sw, u32 *nsw, u32 pad)
{
    if (chan)
        return btn;
    ST->pad_ptr = pad;
    ST->frames++;

    /* each press starts a short run of swing flags: the game's own gesture detector would raise
     * them for a few frames per flick, and sees each rising edge as one swing */
    if (ST->req_sw && !ST->sw_prev) {
        s32 x = ST->req_sx, y = ST->req_sy;
        u32 bit;
        if (y > 35 && y >= (x < 0 ? -x : x))
            bit = SWING_UP;
        else if (y < -35 && -y >= (x < 0 ? -x : x))
            bit = SWING_DOWN;
        else if (x < -35)
            bit = SWING_LEFT;
        else if (x > 35)
            bit = SWING_RIGHT;
        else
            bit = (ST->alt ^= 1) ? SWING_RIGHT : SWING_LEFT;
        ST->sw_bit = (u8)bit;
        ST->sw_t = SWING_FRAMES;
    }
    ST->sw_prev = ST->req_sw;
    if (ST->req_kick && !ST->nsw_prev) {
        ST->nsw_bit = KICK_BIT;
        ST->nsw_t = SWING_FRAMES;
    }
    ST->nsw_prev = ST->req_kick;

    if (ST->sw_t) {
        ST->sw_t--;
        *sw |= ST->sw_bit;
    }
    if (ST->nsw_t) {
        ST->nsw_t--;
        *nsw |= ST->nsw_bit;
    }
    btn |= ST->vbtn;
#ifdef DEBUG_FEED
    ST->acc_btn |= btn;
    ST->acc_sw |= *sw;
    ST->acc_nsw |= *nsw;
    btn |= ST->dbg_vbtn;
    *sw |= ST->dbg_sw;
    *nsw |= ST->dbg_nsw;
#endif
    return btn;
}
#endif
