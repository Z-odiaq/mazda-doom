// Doom on the screen of a Mazda Connect (i.MX6, 800x480).
// Draws on the video layer above the car's own screen, reads the touchscreen and the commander knob.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>

#include "doomkeys.h"
enum { D_UP = KEY_UPARROW, D_DOWN = KEY_DOWNARROW, D_LEFT = KEY_LEFTARROW, D_RIGHT = KEY_RIGHTARROW,
       D_FIRE = KEY_FIRE, D_USE = KEY_USE, D_ENTER = KEY_ENTER, D_ESC = KEY_ESCAPE, D_MAP = KEY_TAB,
       D_NEXT = ']', D_PREV = '[' };
#undef KEY_TAB
#undef KEY_ENTER
#undef KEY_BACKSPACE
#undef KEY_MINUS
#undef KEY_EQUALS
#undef KEY_PAUSE
#undef KEY_HOME
#undef KEY_END
#undef KEY_INS
#undef KEY_CAPSLOCK
#undef KEY_NUMLOCK
#undef KEY_F1
#undef KEY_F2
#undef KEY_F3
#undef KEY_F4
#undef KEY_F5
#undef KEY_F6
#undef KEY_F7
#undef KEY_F8
#undef KEY_F9
#undef KEY_F10
#undef KEY_F11
#undef KEY_F12
#include <linux/input.h>

#include "doomtype.h"
#include "i_system.h"
#include "i_video.h"
#include "m_controls.h"
#include "doomgeneric.h"
#include "car_buttons.h"

#define W 800
#define H 480
#define GX 80
#define GW 640
#define DEAD 22

extern boolean menuactive;
extern int messageToPrint;

struct mxcfb_gbl_alpha { int enable, alpha; };
struct mxcfb_pos { uint16_t x, y; };
struct mxcfb_color_key { int enable; uint32_t key; };
#define MXCFB_SET_GBL_ALPHA _IOW('F', 0x21, struct mxcfb_gbl_alpha)
#define MXCFB_SET_CLR_KEY _IOW('F', 0x22, struct mxcfb_color_key)
#define MXCFB_SET_OVERLAY_POS _IOWR('F', 0x24, struct mxcfb_pos)

static int fb = -1, isfb, pages, page, touch = -1, knob = -1, maxx = 4095, maxy = 4095;
static uint16_t *mem;
static size_t memlen;
static struct fb_var_screeninfo var, oldvar;
static int stride = W;
static uint16_t pal[256];
static volatile sig_atomic_t stop;

static void on_signal(int s) { (void)s; stop = 1; }

static void screen_off(void)
{
    if (fb < 0) return;
    if (isfb) {
        ioctl(fb, FBIOBLANK, FB_BLANK_POWERDOWN);
        if (mem) memset(mem, 0, memlen);
        ioctl(fb, FBIOPUT_VSCREENINFO, &oldvar);
        ioctl(fb, FBIOBLANK, FB_BLANK_POWERDOWN);
    }
    close(fb);
    fb = -1;
}

static int open_grab(const char *env, const char *path)
{
    const char *p = getenv(env);
    int f = open(p ? p : path, O_RDONLY | O_NONBLOCK);
    if (f < 0) { fprintf(stderr, "%s: %s\n", path, strerror(errno)); return -1; }
    if (!p && ioctl(f, EVIOCGRAB, 1) < 0) fprintf(stderr, "%s: cannot take over: %s\n", path, strerror(errno));
    return f;
}

void DG_Init(void)
{
    const char *path = getenv("DOOM_FB");
    struct fb_fix_screeninfo fix;
    struct mxcfb_pos pos = { 0, 0 };
    struct mxcfb_gbl_alpha alpha = { 1, 255 };
    struct mxcfb_color_key key = { 0, 0 };
    struct input_absinfo abs;
    int i, y;

    signal(SIGTERM, on_signal); signal(SIGINT, on_signal); signal(SIGHUP, on_signal);
    fb = open(path ? path : "/dev/fb1", O_RDWR);
    if (fb < 0) I_Error("cannot open the screen: %s", strerror(errno));
    isfb = !ioctl(fb, FBIOGET_VSCREENINFO, &oldvar);
    if (isfb) {
        var = oldvar;
        var.xres = var.xres_virtual = W;
        var.yres = H; var.yres_virtual = H * 3;
        var.xoffset = var.yoffset = 0;
        var.bits_per_pixel = 16;
        var.nonstd = 0;
        var.red = (struct fb_bitfield){ 11, 5, 0 };
        var.green = (struct fb_bitfield){ 5, 6, 0 };
        var.blue = (struct fb_bitfield){ 0, 5, 0 };
        var.transp = (struct fb_bitfield){ 0, 0, 0 };
        var.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
        if (ioctl(fb, FBIOPUT_VSCREENINFO, &var) < 0) I_Error("cannot set the screen: %s", strerror(errno));
        ioctl(fb, FBIOGET_VSCREENINFO, &var);
        ioctl(fb, FBIOGET_FSCREENINFO, &fix);
        if (var.bits_per_pixel != 16 || var.xres != W || var.yres != H) I_Error("wrong screen mode");
        stride = fix.line_length / 2;
        memlen = fix.smem_len;
        pages = var.yres_virtual / H;
    } else {
        pages = 3;
        memlen = W * H * 2 * pages;
        if (ftruncate(fb, memlen)) I_Error("test screen");
    }
    if (pages > 3) pages = 3;
    mem = mmap(NULL, memlen, PROT_READ | PROT_WRITE, MAP_SHARED, fb, 0);
    if (mem == MAP_FAILED) { mem = NULL; I_Error("cannot map the screen: %s", strerror(errno)); }
    memset(mem, 0, memlen);
    for (i = 0; i < pages; i++)
        for (y = 0; y < H; y++) {
            uint16_t *row = mem + (i * H + y) * stride;
            memcpy(row, car_left + y * GX, GX * 2);
            memcpy(row + GX + GW, car_right + y * GX, GX * 2);
        }
    I_AtExit(screen_off, true);
    if (isfb) {
        ioctl(fb, FBIOBLANK, FB_BLANK_UNBLANK);
        if (ioctl(fb, MXCFB_SET_OVERLAY_POS, &pos) < 0) perror("overlay position");
        if (ioctl(fb, MXCFB_SET_GBL_ALPHA, &alpha) < 0) perror("alpha");
        if (ioctl(fb, MXCFB_SET_CLR_KEY, &key) < 0) perror("color key");
    }
    touch = open_grab("DOOM_TOUCH", "/dev/input/filtered-touchscreen0");
    knob = open_grab("DOOM_KNOB", "/dev/input/filtered-keyboard0");
    if (touch >= 0 && !ioctl(touch, EVIOCGABS(ABS_MT_POSITION_X), &abs) && abs.maximum > 0) maxx = abs.maximum;
    if (touch >= 0 && !ioctl(touch, EVIOCGABS(ABS_MT_POSITION_Y), &abs) && abs.maximum > 0) maxy = abs.maximum;
    fprintf(stderr, "screen %d pages, stride %d, touch %d x %d\n", pages, stride, maxx, maxy);
}

static inline uint16_t mix(uint16_t a, uint16_t b) { return (a & b) + (((a ^ b) & 0xf7de) >> 1); }

void DG_DrawFrame(void)
{
    static uint16_t row[GW];
    uint16_t *dst;
    int x, y;
    if (stop) { I_Quit(); }
    if (palette_changed) {
        for (x = 0; x < 256; x++) pal[x] = (colors[x].r >> 3) << 11 | (colors[x].g >> 2) << 5 | colors[x].b >> 3;
        palette_changed = false;
    }
    page = (page + 1) % pages;
    dst = mem + page * H * stride + GX;
    // 320x200 becomes 640x480: Doom's pixels were taller than wide. Rows that fall between two are blended.
    for (y = 0; y < H; y++, dst += stride) {
        int a = y * 5 / 12, b = ((y + 1) * 5 - 1) / 12;
        const uint8_t *s = DG_ScreenBuffer + a * 320, *t = DG_ScreenBuffer + b * 320;
        if (a == b) for (x = 0; x < 320; x++) row[x * 2] = row[x * 2 + 1] = pal[s[x]];
        else for (x = 0; x < 320; x++) row[x * 2] = row[x * 2 + 1] = mix(pal[s[x]], pal[t[x]]);
        memcpy(dst, row, sizeof row);
    }
    if (isfb) {
        var.yoffset = page * H;
        ioctl(fb, FBIOPAN_DISPLAY, &var);
    }
}

uint32_t DG_GetTicksMs(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000ull + t.tv_nsec / 1000000);
}
void DG_SleepMs(uint32_t ms) { usleep(ms * 1000); }
void DG_SetWindowTitle(const char *t) { (void)t; }

// ---- controls ----
// Every finger and every knob button keeps the Doom key it got when it was pressed,
// so opening a menu with a held button does not press something else.
static struct { int down, was, x, y, ox, oy, key, moved; uint32_t t; } fing[10];
static int slot, held[8];
static uint8_t isdown[256], want[256];
static struct { uint8_t down, key; } q[256];
static uint8_t qr, qw;

static void push(int down, int key) { q[qw].down = down; q[qw++].key = key; }
static void pulse(int key) { push(1, key); push(0, key); }
static int fire_key(void) { return messageToPrint ? 'y' : menuactive ? D_ENTER : D_FIRE; }

static void fingers(void)
{
    int i;
    for (i = 0; i < 10; i++) {
        if (fing[i].down && !fing[i].was) {
            int x = fing[i].x, y = fing[i].y;
            fing[i].key = 0; fing[i].moved = 0;
            fing[i].ox = x; fing[i].oy = y;
            fing[i].t = DG_GetTicksMs();
            if (x < GX) {
                if (y < 120) stop = 1;
                else if (y < 240) pulse(D_ESC);
                else if (y < 360) pulse(D_MAP);
                else pulse(D_NEXT);
                fing[i].key = -1;
            } else if (x >= GX + GW) fing[i].key = y < 160 ? D_USE : fire_key();
        } else if (!fing[i].down && fing[i].was) {
            if (!fing[i].key && !fing[i].moved && DG_GetTicksMs() - fing[i].t < 350)
                pulse(menuactive || messageToPrint ? fire_key() : D_USE);
        }
        fing[i].was = fing[i].down;
    }
}

static void read_touch(void)
{
    struct input_event e;
    while (read(touch, &e, sizeof e) == sizeof e) {
        if (e.type == EV_ABS && e.code == ABS_MT_SLOT) slot = e.value;
        else if (e.type == EV_ABS && slot >= 0 && slot < 10) {
            if (e.code == ABS_MT_TRACKING_ID) fing[slot].down = e.value >= 0;
            else if (e.code == ABS_MT_POSITION_X) fing[slot].x = e.value * W / (maxx + 1);
            else if (e.code == ABS_MT_POSITION_Y) fing[slot].y = e.value * H / (maxy + 1);
        } else if (e.type == EV_KEY && e.code == BTN_TOUCH && !e.value) {
            int i;
            for (i = 0; i < 10; i++) fing[i].down = 0;
        } else if (e.type == EV_SYN && e.code == SYN_REPORT) fingers();
    }
}

static void read_knob(void)
{
    struct input_event e;
    while (read(knob, &e, sizeof e) == sizeof e) {
        if (e.type != EV_KEY || e.value > 1) continue;
        switch (e.code) {
            case KEY_UP: held[0] = e.value ? D_UP : 0; break;
            case KEY_DOWN: held[1] = e.value ? D_DOWN : 0; break;
            case KEY_LEFT: held[2] = e.value ? D_LEFT : 0; break;
            case KEY_RIGHT: held[3] = e.value ? D_RIGHT : 0; break;
            case KEY_ENTER: held[4] = e.value ? fire_key() : 0; break;
            case KEY_R: case KEY_T: case KEY_E: held[5] = e.value ? D_USE : 0; break;
            case KEY_N: if (e.value) pulse(menuactive ? D_UP : D_PREV); break;     // knob turned
            case KEY_M: if (e.value) pulse(menuactive ? D_DOWN : D_NEXT); break;
            case KEY_BACKSPACE: if (e.value) pulse(D_ESC); break;
            case KEY_HOME: case KEY_Z: case KEY_X: if (e.value) stop = 1; break;   // Home and phone buttons leave
        }
    }
}

static void controls(void)
{
    int i;
    if (touch >= 0) read_touch();
    if (knob >= 0) read_knob();
    memset(want, 0, sizeof want);
    for (i = 0; i < 8; i++) want[held[i]] = 1;
    for (i = 0; i < 10; i++) {
        if (!fing[i].down) continue;
        if (fing[i].key > 0) want[fing[i].key] = 1;
        else if (!fing[i].key) {
            // The picture is a joystick that starts where the finger lands.
            int dx = fing[i].x - fing[i].ox, dy = fing[i].y - fing[i].oy;
            if (dx < -DEAD) want[D_LEFT] = 1;
            if (dx > DEAD) want[D_RIGHT] = 1;
            if (dy < -DEAD) want[D_UP] = 1;
            if (dy > DEAD) want[D_DOWN] = 1;
            if (abs(dx) > DEAD || abs(dy) > DEAD) fing[i].moved = 1;
        }
    }
    for (i = 1; i < 256; i++)
        if (want[i] != isdown[i]) { push(want[i], i); isdown[i] = want[i]; }
}

int DG_GetKey(int *pressed, unsigned char *key)
{
    static uint32_t last;
    uint32_t t = DG_GetTicksMs();
    if (qr == qw && t != last) { last = t; controls(); }
    if (qr == qw) return 0;
    *pressed = q[qr].down;
    *key = q[qr++].key;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--screen-off")) {   // tidy up after a crash
        fb = open("/dev/fb1", O_RDWR);
        return fb < 0 || ioctl(fb, FBIOBLANK, FB_BLANK_POWERDOWN) < 0;
    }
    doomgeneric_Create(argc, argv);
    key_prevweapon = D_PREV;
    key_nextweapon = D_NEXT;
    joybspeed = 29;   // always run
    for (;;) doomgeneric_Tick();
}
