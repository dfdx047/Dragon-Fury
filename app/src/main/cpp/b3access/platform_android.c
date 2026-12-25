/* Android platform layer for BlindChallengerX's Budokai 3 Access reader,
 * inside Dragon Fury (Android integration).
 *
 * The seven logic files in core/ are the reader's own, unchanged except for
 * one line of access.h (gptr() uses the runtime guest base instead of the
 * PC's fixed arena). This file replaces dllmain.c / speech.c / guest.c /
 * pad.c / health.c, which are Win32 delivery and injection machinery:
 *
 *  - guest memory: base supplied by the C++ glue; validity from a cached
 *    /proc/self/maps (see guest_ok)
 *  - hooks: a registry the glue drains. The glue owns the real
 *    REX_HOOK_RAWs and calls the reader's handlers as observers, so the
 *    "original" each handler calls is a no-op here
 *  - pad: player 1's X_INPUT_STATE read straight from guest memory
 *  - speech: one sink the glue points at Kotlin's TextToSpeech; every line
 *    also lands in logcat as "SAY:" so a phone session can be compared
 *    against what was heard
 *  - audio: the reader synthesizes stereo PCM itself; waveOut becomes an
 *    AAudio stream
 *  - self check: the texture-pack sanity check from health.c, in Android
 *    form. It protected the PC mod against port plumbing changes; here the
 *    hooks are link-time facts, but the check still catches the failure
 *    that matters (the text hook running without ever seeing game data),
 *    and its log line is how a phone session proves menus read correctly
 */
#include "access.h"
#include <mmsystem.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <android/log.h>
#include <aaudio/AAudio.h>

wchar_t g_game_dir[MAX_PATH];
wchar_t g_mod_dir[MAX_PATH];
volatile LONG g_inflight;
volatile LONG g_bind_calls, g_bind_sane;

/* Set by the self check when the text hook clearly isn't seeing game data.
 * The glue checks it before calling any observer, and the poll loop stops
 * speaking, so the game keeps running cleanly either way. */
volatile int g_access_disabled;

/* ---- guest memory ---- */
uint8_t *g_access_guest_base;
void access_set_guest_base(uint8_t *b) { if (!g_access_guest_base) g_access_guest_base = b; }

/* Is this guest range readable right now?
 *
 * The PC code asks Windows which pages are committed. Here the arena is a
 * big reservation where uncommitted ranges are PROT_NONE, and reading one
 * is a crash, not a zero. mincore can't tell the difference (it succeeds
 * on PROT_NONE), and the ReXGlue Memory queries take heap locks, which I
 * don't want inside a hook that runs hundreds of times a frame. So: a
 * bitmap of readable 64 KB guest pages, rebuilt from /proc/self/maps on a
 * miss, at most a few times a second. A page the game decommits after we
 * cached it is the same risk the PC cache carries; the game's heaps stay
 * committed in practice. */
static volatile LONG g_okpages[65536 / 32];
static pthread_mutex_t g_maps_lock = PTHREAD_MUTEX_INITIALIZER;
static DWORD g_maps_last;

static void refresh_maps(void) {
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return;
    uintptr_t base = (uintptr_t)g_access_guest_base;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        unsigned long long lo, hi; char perms[8] = {0};
        if (sscanf(line, "%llx-%llx %7s", &lo, &hi, perms) != 3) continue;
        if (perms[0] != 'r') continue;
        if (hi <= base || lo >= base + 0x100000000ULL) continue;
        uint64_t g_lo = lo < base ? 0 : lo - base;
        uint64_t g_hi = hi - base > 0x100000000ULL ? 0x100000000ULL : hi - base;
        /* Only whole 64 KB guest pages inside a readable range count, so a
         * range that ends mid-page can't vouch for the rest of the page. */
        for (uint64_t pg = (g_lo + 0xFFFF) >> 16; (pg + 1) << 16 <= g_hi; pg++)
            __sync_fetch_and_or(&g_okpages[pg >> 5], (LONG)(1u << (pg & 31)));
    }
    fclose(f);
}

int guest_ok(uint32_t a, uint32_t len) {
    if (!g_access_guest_base) return 0;
    if (!len) return 1;
    uint32_t last = a + len - 1; if (last < a) return 0;
    for (int attempt = 0; attempt < 2; attempt++) {
        int ok = 1;
        for (uint32_t pg = a >> 16; pg <= last >> 16; pg++)
            if (!(g_okpages[pg >> 5] & (1u << (pg & 31)))) { ok = 0; break; }
        if (ok) return 1;
        if (attempt) break;
        DWORD now = GetTickCount();
        if (pthread_mutex_trylock(&g_maps_lock) != 0) return 0;
        if (now - g_maps_last >= 200) { g_maps_last = now; refresh_maps(); }
        pthread_mutex_unlock(&g_maps_lock);
    }
    return 0;
}
uint32_t g32(uint32_t a){ return guest_ok(a,4)?__builtin_bswap32(*(uint32_t*)gptr(a)):0; }
uint16_t g16(uint32_t a){ return guest_ok(a,2)?__builtin_bswap16(*(uint16_t*)gptr(a)):0; }
uint8_t  g8 (uint32_t a){ return guest_ok(a,1)?*gptr(a):0; }
float gf(uint32_t a){ uint32_t v=g32(a); float f; memcpy(&f,&v,4); return f; }
void w32(uint32_t a,uint32_t v){ if(guest_ok(a,4)) *(uint32_t*)gptr(a)=__builtin_bswap32(v); }

/* ---- hooks: registry the C++ glue drains ----
 * The handlers only read registers and guest memory, then call their
 * original. The glue runs the real function itself, so the original bound
 * here is a no-op. */
static void orig_noop(PPCContext *c, uint8_t *b) { (void)c; (void)b; }
struct hook_reg { uint32_t guest; void *detour; };
static struct hook_reg g_hooks[16]; static int g_nhooks;
int guest_hook(uint32_t guest, void *detour, void **orig){
    if (g_nhooks>=16) return 0;
    *orig = (void *)orig_noop;
    g_hooks[g_nhooks++] = (struct hook_reg){guest,detour}; return 1;
}
void *access_detour(uint32_t guest){
    for (int i = 0; i < g_nhooks; i++) if (g_hooks[i].guest == guest) return g_hooks[i].detour;
    return NULL;
}
void guest_hooks_apply(void){}
int guest_hooks_bad(void){ return 0; }
int guest_ready(void){ return g_access_guest_base!=NULL; }
void *guest_host_fn(uint32_t g){ (void)g; return NULL; }
uint32_t guest_fn_of_host(uintptr_t r){ (void)r; return 0; }
void tools_init(void){} void tools_shutdown(void){} void tools_poll(void){}

/* ---- self check (health.c, Android form) ---- */
static int g_checked; static DWORD g_since;
void selfcheck_log_versions(void){
    log_line("Budokai 3 Access %s reader inside Dragon Fury ; "
             "reader tested on PC against port 1.4.3.1, this port is newer", MOD_VERSION);
}
void selfcheck_fail(const char *what){
    if (g_access_disabled) return;
    g_access_disabled = 1;
    log_line("SELF CHECK FAILED: %s (bind calls %ld, sane %ld)", what,
             (long)g_bind_calls, (long)g_bind_sane);
    speakf(0, "Budokai 3 Access: %s. The reader has switched itself off so the game keeps running.", what);
}
int selfcheck_failed(void){ return g_access_disabled; }
void selfcheck_poll(void){
    if (g_checked || g_access_disabled) return;
    DWORD now = GetTickCount();
    if (!g_since) g_since = now;
    if (g_bind_sane > 0) {
        g_checked = 1;
        log_line("self check passed (%ld texture calls, %ld real packs)",
                 (long)g_bind_calls, (long)g_bind_sane);
        return;
    }
    if (g_bind_calls > 2000 && now - g_since > 20000)
        selfcheck_fail("the game's text hook sees no game data");
}

/* ---- pad: guest X_INPUT_STATE ----
 * The netplay hook documents the destination as 0x8238B680 + 16*user
 * (packet u32, buttons u16 at +4, triggers +6/+7, sticks +8..+14, all
 * big-endian). Button injection was a PC testing convenience and isn't
 * carried over. */
volatile uint16_t g_pad_buttons;
volatile uint8_t g_pad_lt, g_pad_rt;
volatile int16_t g_pad_lx, g_pad_ly, g_pad_rx, g_pad_ry;
void pad_init(void){} void pad_shutdown(void){}
void pad_inject(const char*n,int ms){(void)n;(void)ms;}
void pad_pin(uint32_t a,uint32_t v,int ms){(void)a;(void)v;(void)ms;}
void access_read_pad(void){
    const uint32_t st = 0x8238B680u;
    if (!guest_ok(st, 16)) return;
    g_pad_buttons = g16(st + 4);
    g_pad_lt = g8(st + 6); g_pad_rt = g8(st + 7);
    g_pad_lx = (int16_t)g16(st + 8);  g_pad_ly = (int16_t)g16(st + 10);
    g_pad_rx = (int16_t)g16(st + 12); g_pad_ry = (int16_t)g16(st + 14);
}

/* ---- speech seam: one sink ----
 * All 85 speaking call sites go through speak()/speakf()/speak_utf8() with
 * an interrupt flag. The glue points the sink at Kotlin, where interrupt
 * maps to TextToSpeech QUEUE_FLUSH and its absence to QUEUE_ADD. An empty
 * string means stop. */
void (*access_speech_sink)(const char *utf8, int interrupt);
static char g_last[2048];
char *to_utf8(const wchar_t *w){ return w?shim_w2c(w):NULL; }
wchar_t *from_utf8(const char *s){
    if(!s) return NULL; size_t n=strlen(s);
    wchar_t *w=malloc((n+1)*sizeof(wchar_t)); size_t o=0;
    for(size_t i=0;i<n;){ unsigned char c=s[i]; unsigned v; int k;
        if(c<0x80){v=c;k=1;} else if((c&0xE0)==0xC0){v=c&31;k=2;}
        else if((c&0xF0)==0xE0){v=c&15;k=3;} else {v=c&7;k=4;}
        for(int j=1;j<k && i+j<n;j++) v=(v<<6)|(s[i+j]&63);
        w[o++]=v; i+=k; }
    w[o]=0; return w;
}
void speak_utf8(const char *text, int interrupt){
    if(!text||!*text) return;
    snprintf(g_last,sizeof g_last,"%s",text);
    __android_log_print(ANDROID_LOG_INFO,"b3access","SAY%s: %s",interrupt?"":"+",text);
    if(access_speech_sink) access_speech_sink(text,interrupt);
}
void speak(const wchar_t *text, int interrupt){
    if(!text||!*text) return;
    wchar_t *ps=buttons_rewrite(text);
    char *u=to_utf8(ps?ps:text);
    if(u) speak_utf8(u,interrupt);
    free(u); free(ps);
}
void speakf(int interrupt, const char *fmt, ...){
    char buf[1024]; va_list ap; va_start(ap,fmt);
    vsnprintf(buf,sizeof buf,fmt,ap); va_end(ap);
    speak_utf8(buf,interrupt);
}
void speak_repeat(void){
    if(g_last[0]){
        __android_log_print(ANDROID_LOG_INFO,"b3access","SAY: %s",g_last);
        if(access_speech_sink) access_speech_sink(g_last,1);
    }
}
void speech_stop(void){ if(access_speech_sink) access_speech_sink("",1); }
void speech_init(void){} void speech_shutdown(void){}

void log_line(const char *fmt, ...){
    char buf[1024]; va_list ap; va_start(ap,fmt);
    vsnprintf(buf,sizeof buf,fmt,ap); va_end(ap);
    __android_log_print(ANDROID_LOG_INFO,"b3access","%s",buf);
}
/* Foreground, by construction (fixed 2026-12-19 after the Dragon
 * Universe guide beep kept playing outside the app).
 *
 * The old assumption here was wrong: the game logic pauses on onPause,
 * but the reader's 16 ms poll thread is detached and keeps reading the
 * frozen guest memory, so fight_poll refreshed s_update forever and the
 * guide beep re-issued itself on schedule. The PC code asks Windows for
 * the foreground window; the Android equivalent has to be told.
 *
 * Two layers, either one enough to quiet the reader:
 *  1. GameActivity's onPause/onResume set g_foreground (via Kotlin).
 *  2. A staleness watchdog: the glue stamps g_last_game_call on every
 *     observer call, which only game threads make. If the game soft-locks
 *     or its loop stalls for half a second, the reader treats it as gone
 *     even though the activity is still in front.
 * The audio sink also writes silence while either layer says quiet, so a
 * tone already synthesized (the Ultimate meter, a beep tail) can't leak.
 * Resume needs no special case: onResume sets the flag, the game loop
 * starts calling observers again, and the next poll speaks and tones
 * normally. */
static volatile int g_foreground = 1;
static volatile DWORD g_last_game_call;
void access_set_foreground(int fg){
    g_foreground = fg;
    log_line("reader foreground %s", fg ? "yes" : "no (tones and poll quiet)");
}
void access_note_game_call(void){ g_last_game_call = GetTickCount(); }
int game_has_focus(void){
    if (!g_foreground) return 0;
    DWORD last = g_last_game_call;
    return !last || GetTickCount() - last < 500;
}

/* ---- audio: waveOut over AAudio ----
 * The reader queues 8 buffers of 256 frames (46 ms) and refills the ones
 * marked done. AAudioStream_write copies and blocks until there's room,
 * so marking a buffer done right after the write keeps the same shape,
 * with the stream's own buffer holding the queue. */
MMRESULT waveOutOpen(HWAVEOUT *o, unsigned d, WAVEFORMATEX *f, DWORD_PTR cb, DWORD_PTR i, DWORD fl){
    (void)d; (void)cb; (void)i; (void)fl;
    AAudioStreamBuilder *b = NULL;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return 1;
    AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setSampleRate(b, (int32_t)f->nSamplesPerSec);
    AAudioStreamBuilder_setChannelCount(b, f->nChannels);
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_SONIFICATION);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStream *s = NULL;
    aaudio_result_t r = AAudioStreamBuilder_openStream(b, &s);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK || !s) { log_line("audio: AAudio open failed (%d)", (int)r); return 1; }
    /* About 46 ms of queue, the same as the reader's waveOut setup, but
     * never below two device bursts or the stream crackles. */
    int32_t burst = AAudioStream_getFramesPerBurst(s);
    int32_t want = (int32_t)(f->nSamplesPerSec * 46 / 1000);
    if (want < burst * 2) want = burst * 2;
    AAudioStream_setBufferSizeInFrames(s, want);
    if (AAudioStream_requestStart(s) != AAUDIO_OK) { AAudioStream_close(s); return 1; }
    log_line("audio: AAudio stream, %d Hz, burst %d frames, buffer %d frames",
             (int)AAudioStream_getSampleRate(s), (int)burst,
             (int)AAudioStream_getBufferSizeInFrames(s));
    *o = s; return MMSYSERR_NOERROR;
}
MMRESULT waveOutPrepareHeader(HWAVEOUT o, WAVEHDR *h, unsigned n){ (void)o; (void)n; h->dwFlags |= WHDR_PREPARED; return 0; }
MMRESULT waveOutUnprepareHeader(HWAVEOUT o, WAVEHDR *h, unsigned n){ (void)o; (void)h; (void)n; return 0; }
MMRESULT waveOutWrite(HWAVEOUT o, WAVEHDR *h, unsigned n){
    (void)n;
    AAudioStream *s = o;
    const int16_t *p = (const int16_t *)h->lpData;
    int32_t frames = (int32_t)(h->dwBufferLength / 4);
    /* Second layer of the foreground gate: even a buffer the reader
     * synthesized before onPause landed goes out as silence. The reader
     * refills the buffer before reusing it, so zeroing it is safe. */
    if (!game_has_focus()) memset(h->lpData, 0, h->dwBufferLength);
    int32_t done = 0;
    while (done < frames) {
        /* 100 ms timeout per write: a route change can leave the stream
         * disconnected, and the audio thread must not wedge forever. */
        aaudio_result_t r = AAudioStream_write(s, p + done * 2, frames - done, 100 * 1000000LL);
        if (r < 0) {
            static volatile LONG warned;
            if (InterlockedIncrement(&warned) <= 4)
                log_line("audio: AAudio write error %d (route change? tones may stop)", (int)r);
            usleep(10000);
            break;
        }
        if (r == 0) break;
        done += r;
    }
    h->dwFlags |= WHDR_DONE;
    return 0;
}
MMRESULT waveOutReset(HWAVEOUT o){ if (o) AAudioStream_requestFlush((AAudioStream *)o); return 0; }
MMRESULT waveOutClose(HWAVEOUT o){
    if (o) { AAudioStream_requestStop((AAudioStream *)o); AAudioStream_close((AAudioStream *)o); }
    return 0;
}

/* Entry points for the glue thread. */
void access_start_android(const char *mod_dir){
    wchar_t *w = from_utf8(mod_dir);
    wcsncpy(g_mod_dir, w, MAX_PATH - 1); free(w);
    selfcheck_log_versions();
    buttons_load();
    game_init();
    log_line("reader started (mod dir %s)", mod_dir);
}
void access_poll_android(void){
    if (g_access_disabled) return;
    access_read_pad();
    selfcheck_poll();
    game_poll();
}
