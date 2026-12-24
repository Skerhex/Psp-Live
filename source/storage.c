#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef DSFL_VITA
#include <dirent.h>
#endif

#include "storage.h"

static char s_root[32];
static int s_ok;

int storage_ok(void) { return s_ok; }
const char *storage_root(void) { return s_root; }

void storage_path(char *out, int outLen, const char *sub) { snprintf(out, outLen, "%s/%s", s_root, sub); }

static int is_dir(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

#ifdef DSFL_VITA
/* The app's own files (app0:data) are copied to the memory card once, so the sounds can be swapped there. */
static void copy_file(const char *from, const char *to)
{
    FILE *in = fopen(from, "rb");
    if (!in) return;
    FILE *out = fopen(to, "wb");
    if (out) {
        static char buf[16384];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0) fwrite(buf, 1, n, out);
        fclose(out);
    }
    fclose(in);
}

static int s_overwrite; /* the bundled sounds replace older copies once, when their version changes */
static void copy_tree(const char *from, const char *to, int depth)
{
    DIR *d = opendir(from);
    if (!d) return;
    mkdir(to, 0777);
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char a[192], b[192];
        snprintf(a, sizeof(a), "%s/%s", from, e->d_name);
        snprintf(b, sizeof(b), "%s/%s", to, e->d_name);
        struct stat st;
        if (stat(a, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 3) copy_tree(a, b, depth + 1);
        } else {
            FILE *t = s_overwrite ? NULL : fopen(b, "rb"); /* otherwise never overwrite what the person has changed */
            if (t) fclose(t);
            else copy_file(a, b);
        }
    }
    closedir(d);
}
#endif

int storage_init(void)
{
    s_ok = 0;
    if (!fatInitDefault()) return 0;

#ifdef DSFL_SIM
    static const char *roots[] = { "/tmp/simsd/dsfl" };
#elif defined(DSFL_VITA)
    mkdir("ux0:data/PSP-Live", 0777);
    static const char *roots[] = { "ux0:data/PSP-Live/data" };
#elif defined(DSFL_PSP)
    static const char *roots[] = { "data", "ms0:/PSP/GAME/PSP-Live/data", /* then an older install */ "dsfl", "ms0:/PSP/GAME/DSFL/dsfl" };
#else
    static const char *roots[] = { "sd:/dsfl", "fat:/dsfl", "/dsfl" };
#endif
    for (unsigned i = 0; i < sizeof(roots) / sizeof(roots[0]); i++)
        if (is_dir(roots[i])) {
            strcpy(s_root, roots[i]);
            s_ok = 1;
            break;
        }

    if (!s_ok)
        for (unsigned i = 0; i < sizeof(roots) / sizeof(roots[0]); i++) {
            mkdir(roots[i], 0777);
            if (is_dir(roots[i])) {
                strcpy(s_root, roots[i]);
                s_ok = 1;
                break;
            }
        }
    if (!s_ok) return 0;

#ifdef DSFL_VITA
    {
        char to[96], ver[96], have[24] = "";
        snprintf(ver, sizeof(ver), "%s/.soundver", s_root);
        FILE *vf = fopen(ver, "rb");
        if (vf) {
            if (!fgets(have, sizeof(have), vf)) have[0] = 0;
            fclose(vf);
        }
        s_overwrite = strcmp(have, "hq48-1") != 0; /* 48 kHz sounds: replace the older 32 kHz copies */
        snprintf(to, sizeof(to), "%s/kit", s_root);
        mkdir(to, 0777);
        copy_tree("app0:data/kit", to, 0);
        snprintf(to, sizeof(to), "%s/kits", s_root);
        mkdir(to, 0777);
        copy_tree("app0:data/kits", to, 0);
        if (s_overwrite && (vf = fopen(ver, "wb"))) {
            fputs("hq48-1", vf);
            fclose(vf);
        }
        s_overwrite = 0;
    }
#endif
    static const char *subs[] = { "samples", "kit", "projects", "exports", "rompler", "bounces", "kits", "midi" };
    char p[64];
    for (unsigned i = 0; i < sizeof(subs) / sizeof(subs[0]); i++) {
        storage_path(p, sizeof(p), subs[i]);
        if (!is_dir(p)) mkdir(p, 0777);
    }
    return 1;
}
