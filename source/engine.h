#ifndef DSFL_ENGINE_H
#define DSFL_ENGINE_H

#include <stdint.h>

/* Sounds in a project. Every pattern has its own rack: a list of up to DSFL_RACK of these. A sound that
 * several racks share is copied the moment one of them changes it, so the pool has to be larger than a rack. */
#ifdef DSFL_PSP
#define DSFL_CHANNELS 48
#define DSFL_SYR_PATCHES 16
#else
#define DSFL_CHANNELS 16
#define DSFL_SYR_PATCHES 4
#endif
#define DSFL_RACK 16
#define DSFL_DEFAULT_CHANNELS 5
#define DSFL_PATTERNS 16
#define DSFL_MAX_STEPS 64
#define DSFL_TICKS_PER_STEP 24
#define DSFL_TICKS_PER_BAR (DSFL_TICKS_PER_STEP * 16)
#define DSFL_MAX_NOTES 2048
#ifdef DSFL_PSP
#define DSFL_PL_TRACKS 16 /* the most there can be; a project has plTracks of them */
#else
#define DSFL_PL_TRACKS 8
#endif
#ifdef DSFL_PSP
#define DSFL_PL_SHOWN 5 /* bigger rows: fewer at once */
#else
#define DSFL_PL_SHOWN 8
#endif
/* DSFL_PL_SHOWN: rows of the playlist, and track strips of the mixer, on screen at once */
#define DSFL_PL_BARS 128
#define DSFL_MAX_CLIPS 128
#define DSFL_MIX_INSERTS DSFL_PL_TRACKS
#define DSFL_BPM_MIN 60
#define DSFL_BPM_MAX 200
#define DSFL_MAX_ROLL 4
#define DSFL_PATH_MAX 128
#define DSFL_NAME_MAX 8
#define DSFL_ROOT_KEY 60
#define DSFL_SYR_BYTES 2176

#define CH_FLAG_MONO 1
#define CH_FLAG_BOUNCE 2
#define CH_FLAG_VOICE 4 /* a sampler channel that records the microphone */
#define DSFL_VOX 9

#define NOTE_SLIDE 1

enum { CH_SAMPLER = 0, CH_SYNTH, CH_ROMPLER, CH_SLICER = 4, CH_DRAW, CH_SYRUM, CH_TYPES };
#define DRAW_N 64
#define DSFL_SLICES 16
enum { KIT_808 = 0, KIT_KICK, KIT_CLAP, KIT_HAT, KIT_SNARE, KIT_PERC, KIT_COUNT, KIT_NONE = 255 };

enum { SP_OSC1 = 0, SP_OSC2, SP_OCT2, SP_DETUNE, SP_MIX, SP_CUT, SP_RES, SP_ENV, SP_ATK, SP_DEC, SP_SUS, SP_REL, SP_COUNT };

#define CLIP_AUDIO 1

typedef struct {
    uint8_t on;
    uint8_t vel;
    int8_t pitch;
    uint8_t pad;
} Step;

typedef struct {
    uint16_t start;
    uint16_t len;
    uint8_t key;
    uint8_t vel;
    uint8_t ch;
    uint8_t pat;
    uint8_t flags;
    uint8_t pad[3];
} Note;

typedef struct {
    char name[12];
    uint8_t lenSteps;
    uint8_t color;
    Step steps[DSFL_CHANNELS][DSFL_MAX_STEPS];
} Pattern;

/* The Live view: a grid of slots. A column is a playlist track (and so a mixer strip), a row is a scene. */
#define LIVE_TRACKS DSFL_PL_TRACKS
#define LIVE_SCENES 8
enum { LS_EMPTY = 0, LS_PATTERN, LS_AUDIO };
/* when a launched slot starts: 0 = the global setting */
enum { LQ_GLOBAL = 0, LQ_16TH, LQ_8TH, LQ_BEAT, LQ_HALF, LQ_BAR, LQ_2BAR, LQ_4BAR, LQ_8BAR, LQ_COUNT };
/* what happens when a slot has played its repeats */
enum { LF_STOP = 0, LF_NEXT, LF_PREV, LF_FIRST, LF_ANY, LF_COUNT };
typedef struct {
    uint8_t kind; /* LS_* */
    uint8_t ref; /* the pattern, or the sound channel of an audio slot */
    uint8_t quant; /* LQ_* */
    uint8_t loops; /* repeats before the follow action; 0 = loop for ever */
    uint8_t follow; /* LF_* */
    uint8_t bars; /* an audio slot repeats every this many bars */
    uint8_t pad[2];
} LiveSlot;

typedef struct {
    uint8_t used;
    uint8_t track;
    uint8_t pat;
    uint8_t flags;
    uint16_t bar;
    uint8_t len;
    uint8_t off;
} Clip;

typedef struct {
    char name[DSFL_NAME_MAX];
    uint8_t vol;
    int8_t pan;
    uint8_t mute, solo;
    uint8_t send;
    int8_t eq[3];
    uint8_t rev;
    uint8_t duckSrc;
    uint8_t duckAmt;
    uint8_t duckRel;
    uint8_t dist, comp; /* insert distortion and compressor, 0 = off */
} MixTrack;

#define DELAY_TIMES 5

typedef struct {
    char name[DSFL_NAME_MAX];
    char samplePath[DSFL_PATH_MAX];
    uint8_t vol;
    int8_t pan;
    int8_t pitch;
    uint8_t mute, solo;
    uint8_t mixTrack;
    uint8_t flags;
    uint8_t used;
    uint8_t type;
    uint8_t kit;
    uint8_t preset;
    uint8_t prm[SP_COUNT];
    uint16_t srcBpm;
    uint8_t arpMode;
    uint8_t arpRate;
    uint8_t arpOct;
    uint8_t arpGate;
    uint8_t nSlices;
    uint32_t slice[DSFL_SLICES];
    uint8_t drive;
    int8_t fine;
    uint8_t vox[DSFL_VOX]; /* autotune settings of a voice channel */
    uint16_t pats; /* the patterns whose rack holds this sound, one bit each */
    uint8_t line; /* its place in those racks, smallest first */
    uint8_t patch; /* Syrum: which of the project's patches */
} Channel;

enum { ARP_OFF = 0, ARP_UP, ARP_DOWN, ARP_UPDOWN, ARP_RANDOM, ARP_MODES };
#define ARP_RATES 5
int engine_arp_ticks(int rateIdx);
const char *engine_arp_rate_name(int rateIdx);
const char *engine_arp_mode_name(int mode);

typedef struct {
    uint16_t bpm;
    uint8_t swing;
    uint8_t clipThresh;
    uint8_t clipPost;
    uint8_t numChannels;
    uint8_t curPat;
    uint8_t songMode;
    uint8_t delayTime;
    uint8_t delayFb;
    uint8_t revSize;
    uint8_t revDamp;
    uint16_t plMute;
    uint16_t patKeep; /* patterns the person added: they stay in the list even while empty */
    uint8_t plTracks;
    uint8_t metro;
    char name[16];
    uint16_t loopStart, loopEnd;
    uint16_t playFrom;
    Channel ch[DSFL_CHANNELS];
    Pattern pat[DSFL_PATTERNS];
    uint16_t noteCount;
    Note notes[DSFL_MAX_NOTES];
    Clip clips[DSFL_MAX_CLIPS];
    MixTrack mix[DSFL_MIX_INSERTS + 1];
    uint16_t notesIn[DSFL_PATTERNS][DSFL_CHANNELS];
    uint8_t syrum[DSFL_SYR_PATCHES][DSFL_SYR_BYTES];
    LiveSlot live[LIVE_TRACKS][LIVE_SCENES];
    uint8_t liveQuant; /* LQ_*: when a launch starts, unless the slot says otherwise */
    uint8_t trkCol[DSFL_PL_TRACKS]; /* the colour the person gave a track: 0 none, else a palette place + 1 */
} Project;

typedef struct {
    int8_t cur; /* the scene that plays in this column, -1 none */
    int8_t next; /* waiting for its moment: a scene, -2 = stop, -1 = nothing */
    uint8_t done; /* passes played so far */
    uint32_t start; /* abs of its first tick */
} LiveCol;

typedef struct {
    int playing;
    int step;
    int bar;
    uint32_t tick;
    uint32_t abs;
    uint32_t countIn;
    uint8_t seqOk, seqSong, seqPat, nSrc, nEv, seqFull;
    uint16_t songBars;
    int16_t srcClip[DSFL_PL_TRACKS];
    struct {
        uint8_t src, at, key, vel, ch, flags;
        uint16_t len;
    } ev[48];
    uint8_t linear; /* recording: the song plays straight through, no wrap and no loop */
    uint8_t liveMode; /* the Live grid plays, not the pattern or the song */
    uint8_t liveOk;
    LiveCol live[LIVE_TRACKS];
} Transport;

typedef struct {
    void (*hit)(void *user, int ch, int vel, int semis);
    void (*noteOn)(void *user, int ch, int vel, int semis, uint32_t offAbs);
    void (*slide)(void *user, int ch, int semis, uint32_t ticks, uint32_t offAbs);
    void *user;
    void (*audio)(void *user, int ch, uint32_t offsetTicks);
    void (*beat)(void *user, int accent);
    void (*stop)(void *user, int ch); /* an audio slot ends: let the sound go */
#ifdef DSFL_PSP
    void (*lane)(void *user, int track); /* what follows comes from this playlist track */
#endif
} SeqOut;

void engine_default_project(Project *p);
int engine_tracks(const Project *p); /* how many playlist tracks the project has */
int engine_track_add(Project *p); /* returns the new count, -1 when there is no room */
int engine_track_remove(Project *p); /* the last one, if it is empty and not one of the first eight; -1 otherwise */
int engine_sound_track(const Project *p, int ch); /* 1.. the track this sound is heard on, 0 = none */
void engine_init_pattern(Pattern *pt, int index);
void engine_init_channel(Channel *c, int index);
void engine_set_kit_defaults(Channel *c, int kit);
void engine_rebuild_cache(Project *p);
/* The rack of one pattern: fills out[] with its sounds in order and returns how many. */
int engine_rack(const Project *p, int pat, uint8_t out[DSFL_RACK]);
int engine_in_rack(const Project *p, int pat, int ch);
void engine_rack_add(Project *p, int pat, int ch);
void engine_rack_seed(Project *p, int pat, int from); /* a pattern without sounds gets the rack of "from" */
void engine_rack_fix(Project *p); /* whatever has steps or notes is in that rack */
/* Takes a sound out of one rack. Returns -1 when refused (last sound), 1 when it left the project (the
 * channels after it moved down), 0 when other patterns still use it. */
int engine_rack_remove(Project *p, int pat, int ch);
/* The sound was changed from "pat": the other racks keep what it was. Returns the new channel they use,
 * -1 when nobody else uses it, -2 when there is no room for a copy. */
int engine_rack_split(Project *p, int pat, int ch, const Channel *before, const uint8_t *patch);
int engine_syrum_patch_free(const Project *p); /* a patch no Syrum uses, or -1 */
void engine_clear_channel(Project *p, int pat, int ch);
int engine_pattern_empty(const Project *p, int pat);
int engine_pattern_listed(const Project *p, int pat); /* has something in it, or was added on purpose */
void engine_pattern_clear(Project *p, int pat);

int engine_channel_audible(const Project *p, int ch);
int engine_mix_audible(const Project *p, int track);
int engine_clamp_bpm(int bpm);
int engine_clamp_pitch(int semis);

int engine_note_add(Project *p, const Note *n);
void engine_note_remove(Project *p, int idx);
int engine_note_at(const Project *p, int pat, int ch, int tick, int key);

int engine_clip_at(const Project *p, int track, int bar);
int engine_clip_add(Project *p, int track, int bar, int pat);
int engine_clip_add_audio(Project *p, int track, int bar, int ch, int bars);
int engine_clip_bars(const Project *p, const Clip *c);
int engine_clip_resize(Project *p, int idx, int bars);
int engine_clip_place(Project *p, const Clip *proto, int track, int bar, int except);
int engine_clip_split(Project *p, int idx, int atBar);
int engine_channel_delete(Project *p, int ch);
int engine_channel_dup(Project *p, int ch);
void engine_clip_remove(Project *p, int idx);
int engine_song_bars(const Project *p);
int engine_pattern_bars(const Project *p, int pat);

/* Live: all of these change the transport, so call them with the audio locked. */
const char *engine_live_quant_name(int q);
int engine_live_quant_ticks(const Project *p, int q); /* q = LQ_*; the global one when 0 */
int engine_live_len_ticks(const Project *p, const LiveSlot *s);
int engine_live_filled(const Project *p, int col, int scene);
void engine_live_launch(Transport *t, const Project *p, int col, int scene); /* an empty slot stops the column */
void engine_live_scene(Transport *t, const Project *p, int scene);
void engine_live_stop(Transport *t, int col);
void engine_live_stop_all(Transport *t);
int engine_live_active(const Transport *t); /* how many columns play or wait */
const char *engine_live_follow_name(int f);
void engine_live_remove_channel(Project *p, int ch); /* a sound left or moved: slots that used it follow */
void transport_start(Transport *t);
void transport_stop(Transport *t);

void transport_tick(Transport *t, const Project *p, const SeqOut *out);

int engine_guess_bpm(const char *name, uint32_t ms, int projectBpm);

uint32_t engine_pitch_ratio_q16(int semis);
int engine_delay_ticks(int idx);
const char *engine_delay_name(int idx);

#endif
