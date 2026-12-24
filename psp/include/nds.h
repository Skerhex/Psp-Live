#pragma once
/* Subset of libnds used by DS-FL, implemented for PSP in ../ds_compat.c */
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t s8;
typedef int16_t s16;
typedef void (*VoidFn)(void);
typedef enum { SoundFormat_16Bit = 1, SoundFormat_8Bit = 0 } SoundFormat;
void soundEnable(void);
void soundKill(int id);
int soundPlaySample(const void *data, SoundFormat format, u32 dataSize, u16 freq, u8 volume, u8 pan, bool loop, u16 loopPoint);
bool isDSiMode(void);
void DC_FlushRange(const void *base, u32 size);
#define BUS_CLOCK 33513982
typedef enum { ClockDivider_1, ClockDivider_64, ClockDivider_256, ClockDivider_1024 } ClockDivider;
void timerStart(int timer, ClockDivider divider, u16 ticks, VoidFn callback);
#define IRQ_VBLANK (1 << 0)
void irqSet(u32 irq, VoidFn handler);
void irqEnable(u32 irq);
void swiWaitForIRQ(void);
void defaultExceptionHandler(void);
void scanKeys(void);
u32 keysDown(void);
u32 keysHeld(void);
u32 keysDownRepeat(void);
void keysSetRepeat(u8 delay, u8 repeat);
enum {
    KEY_A = 1,
    KEY_B = 2,
    KEY_SELECT = 4,
    KEY_START = 8,
    KEY_RIGHT = 16,
    KEY_LEFT = 32,
    KEY_UP = 64,
    KEY_DOWN = 128,
    KEY_R = 256,
    KEY_L = 512,
    KEY_X = 1024,
    KEY_Y = 2048,
    KEY_TOUCH = 4096
};
typedef struct {
    u16 rawx, rawy, px, py, z1, z2;
} touchPosition;
void touchRead(touchPosition *d);
#define RGB15(r, g, b) ((u16)((r) | ((g) << 5) | ((b) << 10)))
#define SCREEN_WIDTH 256
#define SCREEN_HEIGHT 192
void lcdMainOnBottom(void);
void lcdMainOnTop(void);
#define MODE_FB0 0x20000
#define MODE_0_2D 0x10000
void videoSetMode(u32 m);
void videoSetModeSub(u32 m);
typedef enum { VRAM_A_LCD = 0 } VRAM_A_TYPE;
typedef enum { VRAM_C_SUB_BG = 4 } VRAM_C_TYPE;
void vramSetBankA(VRAM_A_TYPE a);
void vramSetBankC(VRAM_C_TYPE c);
extern u16 VRAM_A[];
typedef struct PrintConsole PrintConsole;
struct PrintConsole {
    int dummy;
};
typedef enum { BgType_Text4bpp } BgType;
typedef enum { BgSize_T_256x256 } BgSize;
PrintConsole *consoleInit(PrintConsole *c, int layer, BgType t, BgSize s, int mapBase, int tileBase, bool mainDisplay, bool loadGraphics);
void swiWaitForVBlank(void);
int enterCriticalSection(void);
void leaveCriticalSection(int oldIME);
bool setCpuClock(bool speed);
u16 timerTick(int timer);
#define FIFO_MAXMOD 3
#define MODE_5_2D 0x10005
typedef enum { BgType_Bmp16 = 7 } BgTypeBmp;
typedef enum { BgSize_B16_256x256 = 0x40 } BgSizeBmp;
int bgInitSub(int layer, int type, int size, int mapBase, int tileBase);
u16 *bgGetGfxPtr(int id);
void dmaCopy(const void *src, void *dst, u32 size);
void dmaCopyWords(int ch, const void *src, void *dst, u32 size);
