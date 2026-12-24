#include "browser.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <ctype.h>

int browser_is_wav(const char *n)
{
    size_t l = strlen(n);
    if (l < 5) return 0;
    const char *e = n + l - 4;
    return e[0] == '.' && tolower((unsigned char)e[1]) == 'w' && tolower((unsigned char)e[2]) == 'a' && tolower((unsigned char)e[3]) == 'v';
}

static int ci_cmp(const char *a, const char *b)
{
    while (*a && *b) {
        int d = tolower((unsigned char)*a) - tolower((unsigned char)*b);
        if (d) return d;
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

static int entry_less(const BrEntry *a, const BrEntry *b)
{
    if (a->isDir != b->isDir) return a->isDir > b->isDir;
    return ci_cmp(a->name, b->name) < 0;
}

static int list_dir(Browser *b)
{
    DIR *d = opendir(b->dir);
    if (!d) return 0;
    b->count = 0;
    b->sel = 0;
    b->skipped = 0;

    if (strcmp(b->dir, b->root) != 0) {
        strcpy(b->e[0].name, "..");
        b->e[0].isDir = 2;
        b->count = 1;
    }

    struct dirent *de;
    char full[DSFL_PATH_MAX + BR_NAME + 2];
    while ((de = readdir(d)) != NULL) {
        const char *n = de->d_name;
        if (n[0] == '.') continue;
        if (strlen(n) >= BR_NAME || strlen(b->dir) + 1 + strlen(n) >= DSFL_PATH_MAX) {
            b->skipped++;
            continue;
        }
        snprintf(full, sizeof(full), "%s/%s", b->dir, n);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        int isDir = S_ISDIR(st.st_mode);
        if (!isDir && !browser_is_wav(n)) continue;
        if (b->count >= BR_MAX) {
            b->skipped++;
            continue;
        }
        BrEntry *e = &b->e[b->count++];
        strcpy(e->name, n);
        e->isDir = (uint8_t)isDir;
    }
    closedir(d);

    for (int i = 1; i < b->count; i++) {
        BrEntry t = b->e[i];
        int j = i - 1;
        while (j >= 0 && entry_less(&t, &b->e[j])) {
            b->e[j + 1] = b->e[j];
            j--;
        }
        b->e[j + 1] = t;
    }
    if (strcmp(b->dir, b->root) == 0 && b->nRecent) {
        int n = b->nRecent;
        if (b->count + n > BR_MAX) b->count = BR_MAX - n;
        memmove(&b->e[n], &b->e[0], b->count * sizeof(BrEntry));
        for (int i = 0; i < n; i++) {
            const char *bn = strrchr(b->recPath[i], '/');
            snprintf(b->e[i].name, BR_NAME, "%s", bn ? bn + 1 : b->recPath[i]);
            b->e[i].isDir = 3;
            b->e[i].rec = (uint8_t)i;
        }
        b->count += n;
    }
    return 1;
}

void browser_add_recent(Browser *b, const char *path)
{
    int n = b->nRecent, at = n < BR_RECENT ? n : BR_RECENT - 1;
    for (int i = 0; i < n; i++)
        if (!strcmp(b->recPath[i], path)) {
            at = i;
            break;
        }
    if (at == n && n < BR_RECENT) b->nRecent++;
    for (int i = at; i > 0; i--) memcpy(b->recPath[i], b->recPath[i - 1], DSFL_PATH_MAX);
    snprintf(b->recPath[0], DSFL_PATH_MAX, "%s", path);
}

int browser_open(Browser *b, const char *root, const char *startDir)
{
    snprintf(b->root, sizeof(b->root), "%s", root);
    snprintf(b->dir, sizeof(b->dir), "%s", startDir && startDir[0] ? startDir : root);
    if (strncmp(b->dir, b->root, strlen(b->root)) != 0) snprintf(b->dir, sizeof(b->dir), "%s", root);
    if (list_dir(b)) return 1;
    snprintf(b->dir, sizeof(b->dir), "%s", root);
    return list_dir(b);
}

void browser_up(Browser *b)
{
    if (strcmp(b->dir, b->root) == 0) return;
    char prev[BR_NAME];
    char *slash = strrchr(b->dir, '/');
    if (!slash) return;
    snprintf(prev, sizeof(prev), "%s", slash + 1);
    *slash = 0;
    if (strlen(b->dir) < strlen(b->root)) snprintf(b->dir, sizeof(b->dir), "%s", b->root);
    if (!list_dir(b)) {
        snprintf(b->dir, sizeof(b->dir), "%s", b->root);
        list_dir(b);
        return;
    }
    for (int i = 0; i < b->count; i++)
        if (strcmp(b->e[i].name, prev) == 0) {
            b->sel = i;
            break;
        }
}

void browser_move(Browser *b, int delta)
{
    if (b->count == 0) {
        b->sel = 0;
        return;
    }
    b->sel += delta;
    if (b->sel < 0) b->sel = 0;
    if (b->sel >= b->count) b->sel = b->count - 1;
}

int browser_activate(Browser *b, char *outPath, int outLen)
{
    if (b->count == 0) return 0;
    BrEntry *e = &b->e[b->sel];
    if (e->isDir == 2) {
        browser_up(b);
        return 0;
    }
    if (e->isDir == 3) {
        snprintf(outPath, outLen, "%s", b->recPath[e->rec]);
        return 1;
    }
    if (e->isDir) {
        char old[DSFL_PATH_MAX];
        snprintf(old, sizeof(old), "%s", b->dir);
        size_t l = strlen(b->dir);
        if (l + 1 + strlen(e->name) >= sizeof(b->dir)) return 0;
        b->dir[l] = '/';
        strcpy(b->dir + l + 1, e->name);
        if (!list_dir(b)) {
            snprintf(b->dir, sizeof(b->dir), "%s", old);
            list_dir(b);
        }
        return 0;
    }
    snprintf(outPath, outLen, "%s/%s", b->dir, e->name);
    return 1;
}
