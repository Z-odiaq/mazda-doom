// Sound for the car: Doom's effects and its OPL music are mixed here and piped to the car's own aplay.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <pthread.h>
#include <sched.h>
#include <sys/wait.h>
#include <sys/syscall.h>
#include "doomtype.h"
#include "i_sound.h"
#include "m_misc.h"
#include "w_wad.h"
#include "z_zone.h"
#include "opl.h"
#include "opl_queue.h"
#include "opl3.h"

#define RATE 48000
#define FRAMES 512
#define CHANNELS 16

typedef struct { const byte *data; unsigned len, pos, step; int left, right; } voice_t;

static voice_t voices[CHANNELS];
static pthread_mutex_t lock;
static pthread_t thread;
static volatile int running;
static int out = -1;
static pid_t player = -1;

static opl3_chip chip;
static opl_callback_queue_t *queue;
static uint64_t now, paused_for;
static int paused, opl_on;

// ---- OPL chip, as i_oplmusic.c expects it ----
opl_init_result_t OPL_Init(unsigned int port)
{
    (void)port;
    if (!running) return OPL_INIT_NONE;
    OPL_Lock();
    OPL3_Reset(&chip, RATE);
    if (!queue) queue = OPL_Queue_Create();
    opl_on = 1;
    OPL_Unlock();
    return OPL_INIT_OPL2;
}
void OPL_Shutdown(void) { OPL_Lock(); opl_on = 0; OPL_Unlock(); }
void OPL_SetSampleRate(unsigned int rate) { (void)rate; }
void OPL_WriteRegister(int reg, int value) { OPL3_WriteRegBuffered(&chip, reg, value); }
void OPL_Lock(void) { pthread_mutex_lock(&lock); }
void OPL_Unlock(void) { pthread_mutex_unlock(&lock); }
void OPL_SetPaused(int p) { OPL_Lock(); paused = p; OPL_Unlock(); }
void OPL_ClearCallbacks(void) { OPL_Lock(); OPL_Queue_Clear(queue); OPL_Unlock(); }
void OPL_SetCallback(uint64_t us, opl_callback_t cb, void *data)
{
    OPL_Lock();
    OPL_Queue_Push(queue, cb, data, now - paused_for + us);
    OPL_Unlock();
}
void OPL_AdjustCallbacks(float f) { OPL_Lock(); OPL_Queue_AdjustCallbacks(queue, now, f); OPL_Unlock(); }
void OPL_InitRegisters(int opl3)
{
    int r;
    (void)opl3;
    for (r = OPL_REGS_LEVEL; r <= OPL_REGS_LEVEL + OPL_NUM_OPERATORS; ++r) OPL_WriteRegister(r, 0x3f);
    for (r = OPL_REGS_ATTACK; r <= OPL_REGS_WAVEFORM + OPL_NUM_OPERATORS; ++r) OPL_WriteRegister(r, 0);
    for (r = 1; r < OPL_REGS_LEVEL; ++r) OPL_WriteRegister(r, 0);
    OPL_WriteRegister(OPL_REG_TIMER_CTRL, 0x60);
    OPL_WriteRegister(OPL_REG_TIMER_CTRL, 0x80);
    OPL_WriteRegister(OPL_REG_WAVEFORM_ENABLE, 0x20);
    OPL_WriteRegister(OPL_REG_FM_MODE, 0x40);
}

static void music(short *buf, int frames)
{
    // Music events fall between small steps, so the tempo stays even.
    while (frames > 0) {
        int n = frames < 64 ? frames : 64;
        opl_callback_t cb;
        void *data;
        OPL3_GenerateStream(&chip, buf, n);
        now += (uint64_t)n * OPL_SECOND / RATE;
        if (paused) paused_for += (uint64_t)n * OPL_SECOND / RATE;
        while (!OPL_Queue_IsEmpty(queue) && now >= OPL_Queue_Peek(queue) + paused_for) {
            if (!OPL_Queue_Pop(queue, &cb, &data)) break;
            cb(data);
        }
        buf += n * 2;
        frames -= n;
    }
}

// The car is busy with many programs; without this the player runs dry several times a second.
static void urgent(int level)
{
    struct sched_param sp;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = level;
    // musl's own function only reports "not supported"
    if (syscall(SYS_sched_setscheduler, 0, SCHED_FIFO, &sp)) perror("sound priority");
}

static void *mixer(void *arg)
{
    static short buf[FRAMES * 2];
    (void)arg;
    urgent(19);
    while (running) {
        int i, v;
        pthread_mutex_lock(&lock);
        if (opl_on) music(buf, FRAMES);
        else memset(buf, 0, sizeof buf);
        for (i = 0; i < FRAMES * 2; i++) buf[i] = buf[i] > 16383 ? 32767 : buf[i] < -16384 ? -32768 : buf[i] * 2;
        for (v = 0; v < CHANNELS; v++) {
            voice_t *c = &voices[v];
            if (!c->data) continue;
            for (i = 0; i < FRAMES; i++) {
                unsigned p = c->pos >> 16;
                int s, l, r;
                if (p + 1 >= c->len) { c->data = NULL; break; }
                s = (c->data[p] - 128) * 256 + (c->data[p + 1] - c->data[p]) * (int)((c->pos & 0xffff) >> 8);
                l = buf[i * 2] + s * c->left / 256;
                r = buf[i * 2 + 1] + s * c->right / 256;
                buf[i * 2] = l > 32767 ? 32767 : l < -32768 ? -32768 : l;
                buf[i * 2 + 1] = r > 32767 ? 32767 : r < -32768 ? -32768 : r;
                c->pos += c->step;
            }
        }
        pthread_mutex_unlock(&lock);
        {
            const char *p = (const char *)buf;
            size_t left = sizeof buf;
            while (left) {
                ssize_t n = write(out, p, left);
                if (n <= 0) { running = 0; break; }   // the player is gone: the game goes on without sound
                p += n; left -= n;
            }
        }
    }
    return NULL;
}

// ---- sound effects ----
static boolean snd_init(boolean prefix)
{
    pthread_mutexattr_t a;
    const char *file = getenv("DOOM_SOUND_FILE");   // for tests
    int p[2];
    (void)prefix;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&lock, &a);
    signal(SIGPIPE, SIG_IGN);
    if (file) {
        out = open(file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    } else {
        if (pipe(p)) return false;
#ifdef F_SETPIPE_SZ
        fcntl(p[1], F_SETPIPE_SZ, getenv("DOOM_PIPE") ? atoi(getenv("DOOM_PIPE")) : 8192);
#endif
        player = fork();
        if (player == 0) {
            urgent(20);
            dup2(p[0], 0);
            close(p[0]); close(p[1]);
            execl("/bin/sh", "sh", "-c", getenv("DOOM_PLAYER") ? getenv("DOOM_PLAYER") :
                  "exec aplay -q -D entertainmentMl -t raw -f S16_LE -c 2 -r 48000 --buffer-time=90000", (char *)0);
            _exit(1);
        }
        close(p[0]);
        fcntl(p[1], F_SETFD, FD_CLOEXEC);
        out = p[1];
    }
    running = 1;
    if (pthread_create(&thread, NULL, mixer, NULL)) { running = 0; return false; }
    return true;
}
static void snd_shutdown(void)
{
    if (out < 0) return;
    running = 0;
    if (player > 0) kill(player, SIGTERM);
    pthread_join(thread, NULL);
    close(out);
    if (player > 0) waitpid(player, NULL, 0);
    out = -1;
}
static int snd_lump(sfxinfo_t *s)
{
    char name[9];
    if (s->link) s = s->link;
    M_snprintf(name, sizeof name, "ds%s", s->name);
    return W_CheckNumForName(name);
}
static void snd_update(void) {}
static void volume(voice_t *c, int vol, int sep)
{
    if (vol < 0) vol = 0;
    c->left = (254 - sep) * vol / 127;
    c->right = sep * vol / 127;
}
static void snd_params(int ch, int vol, int sep)
{
    if (ch < 0 || ch >= CHANNELS) return;
    pthread_mutex_lock(&lock);
    volume(&voices[ch], vol, sep);
    pthread_mutex_unlock(&lock);
}
static int snd_start(sfxinfo_t *s, int ch, int vol, int sep)
{
    int lump = s->lumpnum;
    unsigned size, len, rate;
    const byte *d;
    if (ch < 0 || ch >= CHANNELS || lump < 0) return -1;
    size = W_LumpLength(lump);
    d = W_CacheLumpNum(lump, PU_STATIC);
    if (size < 40 || d[0] != 3 || d[1] != 0) return -1;
    rate = d[2] | d[3] << 8;
    len = d[4] | d[5] << 8 | d[6] << 16 | (unsigned)d[7] << 24;
    if (len > size - 8 || len <= 48) return -1;
    pthread_mutex_lock(&lock);
    voices[ch].data = d + 8 + 16;   // 16 padding bytes at both ends
    voices[ch].len = len - 32;
    voices[ch].pos = 0;
    voices[ch].step = (rate << 16) / RATE;
    volume(&voices[ch], vol, sep);
    pthread_mutex_unlock(&lock);
    return ch;
}
static void snd_stop(int ch)
{
    if (ch < 0 || ch >= CHANNELS) return;
    pthread_mutex_lock(&lock);
    voices[ch].data = NULL;
    pthread_mutex_unlock(&lock);
}
static boolean snd_playing(int ch) { return running && ch >= 0 && ch < CHANNELS && voices[ch].data != NULL; }
static void snd_cache(sfxinfo_t *s, int n) { (void)s; (void)n; }

static snddevice_t devices[] = { SNDDEVICE_SB };
sound_module_t DG_sound_module = {
    devices, 1, snd_init, snd_shutdown, snd_lump, snd_update, snd_params, snd_start, snd_stop, snd_playing, snd_cache,
};
int use_libsamplerate = 0; float libsamplerate_scale = 0.65f;   // named in the config file only
