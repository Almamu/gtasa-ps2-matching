/* Hand-decompiled game functions used to identify the compiler build (tools/try-compilers.py, docs/compiler.md).
 *
 *   python tools/try-compilers.py tools/probes/sa_probe.c func_002665C0=0x2665C0 func_003D3BE0=0x3D3BE0 \
 *       func_0026D6E0=0x26D6E0 func_0022CD30=0x22CD30 func_0018DF50=0x18DF50 func_00108680=0x108680 \
 *       --flags=-O4,p --flags=-O4
 */

/* 0x2665C0 (-O4): count the entries a check rejects */
struct List { int a, b, n; };
extern int func_002665A0(struct List *l, int i);
int func_002665C0(struct List *l) {
    int count = 0;
    int i;
    for (i = 0; i < l->n; i++) {
        if (!func_002665A0(l, i))
            count++;
    }
    return count;
}

/* 0x3D3BE0 (-O4,p): a destructor (derived vtable, then base vtable, then delete if asked) */
struct Obj { void *vtbl; };
extern void *D_0065D360[];
extern void *D_0065D3A0[];
extern void func_001018E0(void *p);
struct Obj *func_003D3BE0(struct Obj *self, short flags) {
    if (self) {
        self->vtbl = D_0065D360;
        if (self)
            self->vtbl = D_0065D3A0;
        if (flags > 0)
            func_001018E0(self);
    }
    return self;
}

/* 0x26D6E0 (-O4): lookup in a 12x12 table */
extern int D_00701C40[144];
extern void func_002C1930(int id);
void func_0026D6E0(int x, int y) {
    int id;
    if (x < 0 || x > 11)
        return;
    if (y < 0 || y > 11)
        return;
    id = D_00701C40[y * 12 + x];
    if (id != -1)
        func_002C1930(id + 15080);
}

/* 0x22CD30: CClock::NormaliseGameClock, written as in the PC version's matched source */
extern unsigned short D_0066B8B4; /* ms_nGameClockSeconds */
extern unsigned char D_0066B8B0;  /* ms_nGameClockMinutes */
extern unsigned char D_0066B8AC;  /* ms_nGameClockHours */
extern unsigned char D_0066B8A8;  /* ms_nGameClockDays */
extern unsigned char D_0066B8A4;  /* ms_nGameClockMonths */
void func_0022CD30(void) {
    while (D_0066B8B4 >= 60) {
        D_0066B8B4 -= 60;
        D_0066B8B0++;
    }
    while (D_0066B8B0 >= 60) {
        D_0066B8B0 -= 60;
        D_0066B8AC++;
    }
    while (D_0066B8AC >= 24) {
        D_0066B8A8++;
        D_0066B8AC -= 24;
    }
    while (D_0066B8A8 > 31) {
        D_0066B8A4++;
        D_0066B8A8 = 1;
    }
    while (D_0066B8A4 > 12)
        D_0066B8A4 = 1;
}

/* 0x18DF50 (-O4,p): strcpy; its loop's back-edge is padded to 4 mod 8 (3.0b38+, not b22) */
void func_0018DF50(unsigned char *d, const unsigned char *s) {
    while (*s)
        *d++ = *s++;
    *d = 0;
}

/* 0x108680 (-O4,p): find the first empty string in a list, pass it on */
struct Strs { char pad[0x28]; char **list; };
extern void func_005517A0(char *s);
void func_00108680(struct Strs *s) {
    int i = 0;
    while (s->list[i][0])
        i++;
    func_005517A0(s->list[i]);
}
