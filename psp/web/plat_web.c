/* plat.h in a browser, for trying the PSP port without a console. */
#include <emscripten.h>
#include "plat.h"

static PlatFill s_fill;
static int s_lock;
static double s_next;

uint64_t plat_time_us(void) { return (uint64_t)(emscripten_get_now() * 1000.0); }
void plat_init(void) {}
void plat_fast_cpu(void) {}
int plat_lock(void) { return s_lock ? 0 : (s_lock = 1); }
void plat_unlock(void) { s_lock = 0; }
void plat_audio_start(PlatFill f) { s_fill = f; }
void plat_audio_stop(void) { s_fill = 0; }

void plat_pad(uint32_t *buttons, int *ax, int *ay)
{
    *buttons = (uint32_t)EM_ASM_INT({ return PSP.read(); });
    *ax = EM_ASM_INT({ return PSP.ax; });
    *ay = EM_ASM_INT({ return PSP.ay; });
}

int plat_mouse(int *x, int *y, int *down)
{
    if (!EM_ASM_INT({ return PSP.mouseNew(); })) return 0;
    *x = EM_ASM_INT({ return PSP.mx; });
    *y = EM_ASM_INT({ return PSP.my; });
    *down = EM_ASM_INT({ return PSP.mouseDown(); });
    return 1;
}

void plat_show(const uint16_t *f) { EM_ASM({ PSP.show($0); }, f); }

void plat_vblank(void)
{
    static int16_t buf[512 * 2];
    while (s_fill && EM_ASM_INT({ return PSP.audioNeeds(); })) {
        s_fill(buf, 512);
        EM_ASM({ PSP.audioPush($0, 512); }, buf);
    }
    double now = emscripten_get_now();
    s_next += 1000.0 / 59.94;
    if (s_next < now - 100) s_next = now;
    emscripten_sleep(s_next > now ? (unsigned)(s_next - now) : 0);
}

extern int dsfl_main(int, char **);
EMSCRIPTEN_KEEPALIVE void web_boot(void) { dsfl_main(0, 0); }

int plat_mic_start(void) { return EM_ASM_INT({ return PSP.micStart(); }); }
int plat_mic_read(int16_t *dst, int max) { return EM_ASM_INT({ return PSP.micRead($0, $1); }, dst, max); }
void plat_mic_stop(void) { EM_ASM({ PSP.micOn = false; }); }
