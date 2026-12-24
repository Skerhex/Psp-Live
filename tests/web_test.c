#include "web.h"
#include "project.h"
#include "midi.h"
#include "wav.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>

static int fails;
#define CHECK(x)                                                                                                                           \
    do {                                                                                                                                   \
        if (!(x)) {                                                                                                                        \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x);                                                                            \
            fails++;                                                                                                                       \
        }                                                                                                                                  \
    } while (0)

static int fake_render(void *u, const Project *p, int solo, const char *path, char *err, int n)
{
    (void)u;
    (void)p;
    (void)err;
    (void)n;
    enum { N = 8000 };
    static int16_t d[N];
    for (int i = 0; i < N; i++) d[i] = (int16_t)(((i * (solo + 3)) & 64) ? 8000 : -8000);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    uint8_t h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0, 0x00, 0x7D, 0, 0, 0,
        0xFA, 0, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a' };
    uint32_t ds = N * 2, rs = 36 + ds;
    memcpy(h + 4, &rs, 4);
    memcpy(h + 40, &ds, 4);
    fwrite(h, 1, 44, f);
    fwrite(d, 2, N, f);
    fclose(f);
    return 1;
}
static int renders;
static int counting_render(void *u, const Project *p, int solo, const char *path, char *err, int n)
{
    renders++;
    return fake_render(u, p, solo, path, err, n);
}
static int fake_card(void *u, const char *path)
{
    (void)u;
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    static const unsigned char png[] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    fwrite(png, 1, 8, f);
    fclose(f);
    return 1;
}
static void quiet(void *u, const char *w, int pct)
{
    (void)u;
    (void)w;
    (void)pct;
}

static int gotN;
static char gotArea[8][12];
static void got(void *u, const char *area, const char *path)
{
    (void)u;
    (void)path;
    if (gotN < 8) snprintf(gotArea[gotN++], 12, "%s", area);
}

static long fsize(const char *p)
{
    struct stat st;
    return stat(p, &st) ? -1 : (long)st.st_size;
}

int main(void)
{
    static Project p;
    engine_default_project(&p);
    snprintf(p.name, sizeof(p.name), "Test Beat");
    engine_rebuild_cache(&p);
    if (system("rm -rf /tmp/dsfl_web && mkdir -p /tmp/dsfl_web/root/exports /tmp/dsfl_web/out")) {}
    FILE *f = fopen("/tmp/dsfl_web/root/exports/old_01.wav", "wb");
    fputs("RIFFxxxxWAVE", f);
    fclose(f);
    WebHooks h = { .render = counting_render, .busy = quiet, .card = fake_card, .got = got, .user = NULL, .rate = 32000 };
    char err[64];
    int port = 18000 + (getpid() % 1000);
    CHECK(web_start(port, "/tmp/dsfl_web/root", &h, err, sizeof(err)));
    pid_t kid = fork();
    if (kid == 0) {
        char cmd[4096];
        snprintf(cmd, sizeof(cmd),
                "cd /tmp/dsfl_web/out && for u in / /beat.mid /mix.wav /mix.wav /stems.zip /everything.zip /exports/old_01.wav "
                "/exports/../x /nope /card.png; do "
                "n=$(echo $u | tr '/.' '__'); curl -s -m 20 -o \"f$n\" -w '%%{http_code} %%{size_download}\\n' http://127.0.0.1:%d$u >> "
                "codes.txt; done; "
                "curl -s -m 20 -r 44-99 -o range.bin -w '%%{http_code} %%{size_download}\\n' http://127.0.0.1:%d/mix.wav >> codes.txt; "
                "head -c 300000 /dev/urandom > big.wav; head -c 1200000 /dev/zero > huge.mid; printf 'Keys|Keys|0|127|127|70|127' > "
                "l1.txt; printf 'Keys|Pad|1|2|3|4|5' > l2.txt; printf 'MThd' > a.mid; printf 'z1.wav 60 0 127 0 0\\n' > zones.txt; "
                "for u in 'midi/My%%20Song.mid a.mid' 'samples/big.wav big.wav' 'bank/My%%20SoundFonts/Keys/zones.txt zones.txt' "
                "'bank/My%%20SoundFonts/Keys/z1.wav a.mid' "
                "'midi/..%%%%2Fx.mid a.mid' 'bank/General%%20MIDI/Keys/zones.txt zones.txt' 'samples/x.exe a.mid' 'midi/b.mid huge.mid'; "
                "do set -- "
                "$u; "
                "curl -s -m 30 -T \"$2\" -o /dev/null -w '%%{http_code}\\n' \"http://127.0.0.1:%d/upload/$1\" >> up.txt; done; "
                "curl -s -m 20 -T l1.txt -o /dev/null -w '%%{http_code}\\n' 'http://127.0.0.1:%d/upload/bankline/My%%20SoundFonts' >> "
                "up.txt; "
                "curl -s -m 20 -T l2.txt -o /dev/null -w '%%{http_code}\\n' 'http://127.0.0.1:%d/upload/bankline/My%%20SoundFonts' >> "
                "up.txt; "
                "curl -s -m 20 -o proj.dsfl -w '%%{http_code}\\n' http://127.0.0.1:%d/project.dsfl >> pj.txt; "
                "for u in 'Test%%20Beat.dsfl proj.dsfl' 'Test%%20Beat.dsfl proj.dsfl' 'autosave.dsfl proj.dsfl' 'fake.dsfl a.mid'; do set "
                "-- $u; "
                "curl -s -m 20 -T \"$2\" -o /dev/null -w '%%{http_code}\\n' \"http://127.0.0.1:%d/upload/project/$1\" >> pj.txt; done",
                port, port, port, port, port, port, port);
        _exit(system(cmd));
    }
    int st = 0;
    for (int fr = 0; fr < 60 * 60 * 5; fr++) {
        web_poll(&p);
        if (waitpid(kid, &st, WNOHANG) == kid) break;
        usleep(2000);
    }
    web_stop();
    if (system("cat /tmp/dsfl_web/out/codes.txt")) {}
    FILE *c = fopen("/tmp/dsfl_web/out/codes.txt", "r");
    int code[16] = { 0 }, k = 0;
    long sz[16];
    while (c && k < 16 && fscanf(c, "%d %ld", &code[k], &sz[k]) == 2) k++;
    if (c) fclose(c);
    CHECK(k == 11);
    CHECK(code[9] == 200 && sz[9] == 8);
    CHECK(code[10] == 206 && sz[10] == 56);
    CHECK(code[0] == 200 && code[1] == 200 && code[2] == 200 && code[3] == 200 && code[4] == 200 && code[5] == 200 && code[6] == 200);
    CHECK(code[7] == 404 && code[8] == 404);
    CHECK(renders == 1 + 5);
    CHECK(fsize("/tmp/dsfl_web/out/f_mix_wav") == 44 + 16000);
    CHECK(system("grep -q 'Test Beat' /tmp/dsfl_web/out/f_ && grep -q old_01.wav /tmp/dsfl_web/out/f_ && grep -q '\"bpm\":140' "
                 "/tmp/dsfl_web/out/f_") == 0);
    CHECK(system("cd /tmp/dsfl_web/out && python3 -c \"import zipfile,sys; z=zipfile.ZipFile('f_stems_zip'); assert z.testzip() is None; "
                 "print(z.namelist())\"") == 0);
    CHECK(system("cd /tmp/dsfl_web/out && python3 -c \"import zipfile,sys; z=zipfile.ZipFile('f_everything_zip'); assert z.testzip() is "
                 "None; print(z.namelist())\"") == 0);
    CHECK(system("cd /tmp/dsfl_web/out && head -c 4 f_beat_mid | grep -q MThd") == 0);
    if (system("cat /tmp/dsfl_web/out/up.txt")) {}
    FILE *u = fopen("/tmp/dsfl_web/out/up.txt", "r");
    int uc[16] = { 0 }, un = 0;
    while (u && un < 16 && fscanf(u, "%d", &uc[un]) == 1) un++;
    if (u) fclose(u);
    CHECK(un == 10);
    CHECK(uc[0] == 200 && uc[1] == 200 && uc[2] == 200 && uc[3] == 200);
    CHECK(uc[4] != 200 && uc[5] != 200 && uc[6] != 200 && uc[7] != 200);
    CHECK(uc[8] == 200 && uc[9] == 200);
    CHECK(fsize("/tmp/dsfl_web/root/midi/My Song.mid") == 4);
    CHECK(fsize("/tmp/dsfl_web/root/samples/big.wav") == 300000);
    CHECK(fsize("/tmp/dsfl_web/root/rompler/My SoundFonts/Keys/z1.wav") == 4);
    CHECK(fsize("/tmp/dsfl_web/root/rompler/General MIDI/Keys/zones.txt") < 0 && fsize("/tmp/dsfl_web/root/x.mid") < 0);
    CHECK(system("ls /tmp/dsfl_web/root/samples /tmp/dsfl_web/root/midi | grep -q part") != 0);
    CHECK(system("test \"$(grep -c '^Keys|' '/tmp/dsfl_web/root/rompler/My SoundFonts/bank.txt')\" = 1 && grep -q '^Keys|Pad|1|2|3|4|5' "
                 "'/tmp/dsfl_web/root/rompler/My SoundFonts/bank.txt'") == 0);
    CHECK(gotN >= 4 && !strcmp(gotArea[0], "midi") && !strcmp(gotArea[1], "samples"));
    if (system("cat /tmp/dsfl_web/out/pj.txt")) {}
    FILE *pj = fopen("/tmp/dsfl_web/out/pj.txt", "r");
    int pc[8] = { 0 }, pn = 0;
    while (pj && pn < 8 && fscanf(pj, "%d", &pc[pn]) == 1) pn++;
    if (pj) fclose(pj);
    CHECK(pn == 5 && pc[0] == 200 && pc[1] == 200 && pc[2] == 200 && pc[3] == 200 && pc[4] == 400);
    CHECK(system("head -c 4 /tmp/dsfl_web/out/proj.dsfl | grep -q DSFL") == 0);
    {
        static Project q;
        memset(&q, 0, sizeof(q));
        CHECK(project_load(&q, "/tmp/dsfl_web/root/projects/Test Beat.dsfl") == PRJ_OK && q.bpm == p.bpm &&
                q.numChannels == p.numChannels && !strcmp(q.name, p.name));
    }
    CHECK(fsize("/tmp/dsfl_web/root/projects/Test Beat 2.dsfl") > 0 && fsize("/tmp/dsfl_web/root/projects/autosave 2.dsfl") > 0);
    CHECK(fsize("/tmp/dsfl_web/root/projects/autosave.dsfl") < 0 && fsize("/tmp/dsfl_web/root/projects/fake.dsfl") < 0);
    printf(fails ? "%d FAILURES\n" : "ALL WEB TESTS PASSED\n", fails);
    return fails != 0;
}
