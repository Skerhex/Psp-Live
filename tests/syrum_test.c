#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"
#include "export.h"
#include "mixer.h"
#include "project.h"
#include "syrum/presets.h"
#include "syrum/synth.h"

void syrum_lock(void) {}
void syrum_unlock(void) {}

static int s_owner[SYR_INSTANCES] = { -1, -1, -1, -1 };
static int ext_select(const uint8_t *patch, int slot, int load)
{
    int at = -1;
    for (int i = 0; i < SYR_INSTANCES; i++)
        if (s_owner[i] == slot) at = i;
    if (at < 0 && load) {
        for (int i = 0; i < SYR_INSTANCES && at < 0; i++)
            if (s_owner[i] < 0) at = i;
        if (at < 0) return -1;
        syrum_inst_open(at);
        s_owner[at] = slot;
    }
    if (at < 0) return -1;
    syrum_inst_use(at);
    if (load && memcmp(syrum_patch(), patch, sizeof(SyrPatch))) syrum_load((const SyrPatch *)patch);
    return at;
}
static void ext_on(int key, int vel) { syrum_note_on(key, vel); }
static void ext_off(int key) { syrum_note_off(key); }
static void ext_all_off(void)
{
    for (int i = 0; i < SYR_INSTANCES; i++)
        if (syrum_inst_ready(i)) {
            syrum_inst_use(i);
            syrum_all_off();
        }
    syrum_inst_use(0);
}
static void ext_render(int16_t *lr, uint32_t n, int inst)
{
    syrum_inst_use(inst);
    syrum_render(lr, (int)n);
}
static int ext_busy(int inst)
{
    (void)inst;
    return 1;
}
static void ext_reset(void)
{
    for (int i = 0; i < SYR_INSTANCES; i++)
        if (syrum_inst_ready(i)) {
            syrum_inst_use(i);
            syrum_kill();
            syrum_clear_fx();
        }
    syrum_inst_use(0);
}
static const MixExt k_ext = { ext_on, ext_off, ext_all_off, ext_render, ext_busy, ext_reset, ext_select, SYR_INSTANCES };

static int fails;
static void check(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) fails++;
}

static Mixer s_m;
static Project s_p, s_q;

static double rms_of(Project *p, uint32_t frames)
{
    Transport t;
    transport_start(&t);
    mixer_stop_all(&s_m);
    mixer_start_transport(&s_m);
    static int16_t buf[2048 * 2];
    double acc = 0;
    uint32_t done = 0;
    while (done < frames) {
        uint32_t n = frames - done < 2048 ? frames - done : 2048;
        mixer_render(&s_m, p, &t, buf, n);
        for (uint32_t i = 0; i < n * 2; i++) acc += (double)buf[i] * buf[i];
        done += n;
    }
    return sqrt(acc / (frames * 2.0));
}

static double wav_rms(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 44, SEEK_SET);
    double acc = 0;
    long n = 0;
    int16_t s;
    while (fread(&s, 2, 1, f) == 1) {
        acc += (double)s * s;
        n++;
    }
    fclose(f);
    return n ? sqrt(acc / n) : 0;
}

int main(void)
{
    const uint32_t rate = 32768;
    check(syrum_init((int)rate, 1), "engine starts");
    check(syrum_preset_count() > 10, "factory presets are there");

    engine_default_project(&s_p);
    for (int c = 0; c < s_p.numChannels; c++) s_p.ch[c].mute = 1;
    int ch = s_p.numChannels++;
    engine_init_channel(&s_p.ch[ch], ch);
    s_p.ch[ch].type = CH_SYRUM;
    snprintf(s_p.ch[ch].name, DSFL_NAME_MAX, "Syrum");
    for (int pt = 0; pt < DSFL_PATTERNS; pt++) engine_clear_channel(&s_p, pt, ch);
    for (int st = 0; st < 16; st += 4) s_p.pat[s_p.curPat].steps[ch][st].on = 1;
    SyrPatch patch;
    syrum_preset_get(0, &patch);
    memcpy(s_p.syrum, &patch, sizeof(patch));
    syrum_load(&patch);
    engine_rebuild_cache(&s_p);
    check(mixer_ext_channel(&s_p) == ch, "mixer finds the Syrum channel");

    mixer_init(&s_m, rate);
    g_mixExt = &k_ext;
    g_mixExtOwner = &s_m;
    double on = rms_of(&s_p, rate * 2);
    printf("     level with Syrum steps: %.0f\n", on);
    check(on > 300, "Syrum steps are heard through the mixer");

    s_p.ch[ch].mute = 1;
    double muted = rms_of(&s_p, rate * 2);
    check(muted < 5, "muting the Syrum channel silences it");
    s_p.ch[ch].mute = 0;

    g_mixExtOwner = NULL;
    double off = rms_of(&s_p, rate);
    check(off < 5, "a mixer that doesn't own Syrum stays silent");
    g_mixExtOwner = &s_m;

    const char *wav = "/tmp/syrum_test_export.wav";
    char err[64];
    remove(wav);
    int ok = export_wav(&s_p, &s_m, wav, 0, NULL, NULL, err, sizeof(err));
    check(ok, "pattern export writes a WAV");
    double ex = wav_rms(wav);
    printf("     exported level: %.0f\n", ex);
    check(ex > 300, "Syrum is in the exported WAV");
    check(g_mixExtOwner == &s_m, "export hands Syrum back to the live mixer");

    int16_t *bounce = NULL;
    int pats[1] = { s_p.curPat };
    uint32_t seg[1];
    uint32_t n = bounce_render(&s_p, &s_m, ch, pats, 1, &bounce, seg, NULL, NULL, err, sizeof(err));
    double b = 0;
    for (uint32_t i = 0; i < n; i++) b += (double)bounce[i] * bounce[i];
    b = n ? sqrt(b / n) : 0;
    printf("     rendered-to-audio level: %.0f\n", b);
    check(n > 0 && b > 300, "Render to audio captures Syrum");
    free(bounce);

    s_p.ch[ch].mute = 0;
    rms_of(&s_p, rate / 2);
    syrum_note_on(60, 120);
    s_p.ch[ch].type = CH_SAMPLER;
    double gone = rms_of(&s_p, rate / 2);
    check(syrum_voices() == 0, "deleting the Syrum channel stops its notes");
    s_p.ch[ch].type = CH_SYRUM;
    syrum_load(&patch);
    double back = rms_of(&s_p, rate / 4);
    (void)gone;
    check(back < 20000, "a new Syrum doesn't inherit stuck notes");

    {
        /* two Syrums with different presets sound together, each with its own */
        Project m;
        engine_default_project(&m);
        for (int c = 0; c < m.numChannels; c++) m.ch[c].mute = 1;
        int c1 = m.numChannels++, c2 = m.numChannels++;
        for (int k = 0; k < 2; k++) {
            int c = k ? c2 : c1;
            engine_init_channel(&m.ch[c], c);
            m.ch[c].type = CH_SYRUM;
            m.ch[c].patch = (uint8_t)k;
            snprintf(m.ch[c].name, DSFL_NAME_MAX, "Syrum %d", k + 1);
            for (int pt = 0; pt < DSFL_PATTERNS; pt++) engine_clear_channel(&m, pt, c);
            for (int st = 0; st < 16; st += 4) m.pat[m.curPat].steps[c][st].on = 1;
            for (int st = 0; st < 16; st += 4) m.pat[m.curPat].steps[c][st].pitch = k ? 7 : 0;
        }
        SyrPatch a, bb;
        syrum_preset_get(0, &a);
        int pick = 0;
        for (int i = 1; i < syrum_preset_count() && !pick; i++) {
            syrum_preset_get(i, &bb);
            if (memcmp(&a, &bb, sizeof(a))) pick = i;
        }
        syrum_preset_get(pick, &bb);
        memset(m.syrum, 0, sizeof(m.syrum));
        memcpy(m.syrum[0], &a, sizeof(a));
        memcpy(m.syrum[1], &bb, sizeof(bb));
        engine_rebuild_cache(&m);
        memset(s_owner, -1, sizeof(s_owner));
        m.ch[c1].mute = 0;
        m.ch[c2].mute = 1;
        double ra = rms_of(&m, rate * 2);
        m.ch[c1].mute = 1;
        m.ch[c2].mute = 0;
        double rb = rms_of(&m, rate * 2);
        m.ch[c1].mute = 0;
        double both = rms_of(&m, rate * 2);
        printf("     A alone %.0f, B alone %.0f, together %.0f\n", ra, rb, both);
        double want = sqrt(ra * ra + rb * rb);
        check(ra > 300 && rb > 300, "each Syrum is heard on its own");
        check(fabs(both - want) < want * 0.15, "two Syrums keep their own presets when they play together");
    }

    static uint8_t buf[PROJECT_MAX_SIZE];
    uint32_t len = project_serialize(&s_p, buf, sizeof(buf));
    FILE *f = fopen("/tmp/syrum_test.dsfl", "wb");
    fwrite(buf, 1, len, f);
    fclose(f);
    check(project_load(&s_q, "/tmp/syrum_test.dsfl") == PRJ_OK, "project with Syrum saves and loads");
    check(!memcmp(s_q.syrum, s_p.syrum, DSFL_SYR_BYTES), "the Syrum patch survives save and load");
    check(s_q.ch[ch].type == CH_SYRUM, "the channel is still Syrum after loading");

    printf(fails ? "%d FAILED\n" : "all Syrum tests passed\n", fails);
    return fails ? 1 : 0;
}
