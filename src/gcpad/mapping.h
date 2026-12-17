/* Which pad input does what.  Included by gcpad.c (HOOK_SAMPLE). */

/* GameCube pad -> what the user is doing (h, l: the SI response; see README for the layout) */
static __attribute__((noinline)) void gc_map(struct vin *v, u32 h, u32 l)
{
    u32 b = 0;

    if (h & 0x01000000u) b |= WM_A;                               /* A: jump / confirm */
    if (h & 0x02000000u) b |= WM_B;                               /* B: soul surge / lock on / back */
    if (h & 0x10000000u) b |= WM_PLUS;                            /* Start: pause */
    if ((h & 0x00400000u) || ((l >> 8) & 0xFF) > 0x80) b |= WM_Z; /* L: guard */
    if ((h & 0x00200000u) || (l & 0xFF) > 0x80) b |= WM_C;        /* R: Nunchuk C */
    if (h & 0x00100000u) b |= WM_HOME;                            /* Z: HOME Menu */
    if (h & 0x00080000u) b |= WM_UP;
    if (h & 0x00040000u) b |= WM_DOWN;
    if (h & 0x00020000u) b |= WM_RIGHT;
    if (h & 0x00010000u) b |= WM_LEFT;
    v->btn = b;
    v->sx = gc_axis(h >> 8);
    v->sy = gc_axis(h);
    v->swing = (h & 0x04000000u) ? 1 : 0; /* X: sword */
    v->kick = (h & 0x08000000u) ? 1 : 0;  /* Y: kick */
}

/* real Classic Controller sample -> the same */
static __attribute__((noinline)) void cl_map(struct vin *v, u8 *s)
{
    u32 c = *(u16 *)(s + 0x2A);
    u32 b = 0;

    if (c & CL_A) b |= WM_A;
    if (c & CL_B) b |= WM_B;
    if (c & CL_PLUS) b |= WM_PLUS;
    if (c & CL_MINUS) b |= WM_MINUS;
    if (c & CL_HOME) b |= WM_HOME;
    if (c & (CL_L | CL_ZL)) b |= WM_Z;
    if (c & (CL_R | CL_ZR)) b |= WM_C;
    if (c & CL_UP) b |= WM_UP;
    if (c & CL_DOWN) b |= WM_DOWN;
    if (c & CL_RIGHT) b |= WM_RIGHT;
    if (c & CL_LEFT) b |= WM_LEFT;
    v->btn = b;
    v->sx = cl_axis(*(s16 *)(s + 0x2C));
    v->sy = cl_axis(*(s16 *)(s + 0x2E));
    v->swing = (c & CL_X) ? 1 : 0;
    v->kick = (c & CL_Y) ? 1 : 0;
}
