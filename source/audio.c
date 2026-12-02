// Cowhop 3DS - audio: sound effects on ndsp channels 1-23 with the original gains and
// pitches, and the COWHOP RADIO: the game's tracks plus your own songs from the SD card,
// streamed on their own thread (OGG via Tremor, MP3 via mpg123, PCM WAV directly).
#include "audio.h"
#include <3ds.h>
#ifdef HAVE_TREMOR
#include <tremor/ivorbisfile.h>
#endif
#ifdef HAVE_MPG123
#include <mpg123.h>
#endif
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

// ---------------------------------------------------------------- sound effects
static const struct { const char* file; float gain; } SFX_INFO[SND_COUNT] = {
    { "snd_achievement", 0.67f }, { "snd_skill", 0.45f },      { "snd_coin", 0.05f },
    { "snd_player_hit", 0.7f },   { "snd_land", 0.1f },        { "snd_enemy_hit", 0.4f },
    { "snd_cloud_activate", 0.2f },{ "snd_jump", 0.2f },       { "snd_pop", 0.2f },
    { "snd_activate_secret", 0.1f },{ "snd_error", 0.2f },     { "snd_fart", 0.2f },
    { "snd_nuke", 0.2f },         { "snd_bullet", 0.3f },      { "snd_bcoin", 0.1f },
    { "snd_rocket", 0.4f },       { "snd_jk47", 0.2f },
};

typedef struct { s16* data; u32 samples; u32 rate; float pitch; } SfxData;
static SfxData sfx[SND_COUNT];

#define MUSIC_CH 0
#define SFX_CH_FIRST 1
#define SFX_CH_LAST 23
static ndspWaveBuf sfxBuf[24];
static int chanSnd[24];
static int nextCh = SFX_CH_FIRST;
static bool audioOk;
static float sfxVolume = 0.3f;

static bool load_wav(const char* path, SfxData* out) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    char id[4]; u32 size, rate = 44100; u16 fmt = 0, ch = 1, bits = 16;
    bool ok = false;
    if (fread(id, 1, 4, f) != 4 || memcmp(id, "RIFF", 4) || fread(&size, 4, 1, f) != 1 ||
        fread(id, 1, 4, f) != 4 || memcmp(id, "WAVE", 4)) { fclose(f); return false; }   // RIFF....WAVE
    while (fread(id, 1, 4, f) == 4 && fread(&size, 4, 1, f) == 1) {
        if (!memcmp(id, "fmt ", 4)) {
            long next = ftell(f) + size;
            bool hdr = fread(&fmt, 2, 1, f) == 1 && fread(&ch, 2, 1, f) == 1 && fread(&rate, 4, 1, f) == 1 &&
                       fseek(f, 6, SEEK_CUR) == 0 && fread(&bits, 2, 1, f) == 1;
            if (!hdr || ch == 0) break;
            fseek(f, next, SEEK_SET);
        } else if (!memcmp(id, "data", 4)) {
            if (fmt != 1 || bits != 16) break;
            u32 frames = size / (2 * ch);
            s16* tmp = malloc(size);
            if (!tmp) break;
            if (fread(tmp, 1, size, f) != size) { free(tmp); break; }
            out->data = linearAlloc(frames * 2);
            if (!out->data) { free(tmp); break; }
            for (u32 i = 0; i < frames; i++) out->data[i] = tmp[i * ch];   // keep mono
            free(tmp);
            out->samples = frames; out->rate = rate; out->pitch = 1;
            DSP_FlushDataCache(out->data, frames * 2);
            ok = true; break;
        } else fseek(f, size + (size & 1), SEEK_CUR);
    }
    fclose(f);
    return ok;
}

static float pick3(float a, float b, float c) { int r = rand() % 3; return r == 0 ? a : r == 1 ? b : c; }

void sfx_play(Sfx s, bool low, bool high) {
    if (!audioOk || s < 0 || s >= SND_COUNT || !sfx[s].data) return;
    if (low)  sfx[s].pitch = pick3(1.1f, 1.0f, 0.9f);
    if (high) sfx[s].pitch = pick3(2.1f, 2.0f, 1.9f);
    // find a free channel, else steal the next one round-robin
    int ch = -1;
    for (int i = 0; i <= SFX_CH_LAST - SFX_CH_FIRST; i++) {
        int c = SFX_CH_FIRST + (nextCh - SFX_CH_FIRST + i) % (SFX_CH_LAST - SFX_CH_FIRST + 1);
        if (!ndspChnIsPlaying(c)) { ch = c; break; }
    }
    if (ch < 0) ch = nextCh;
    nextCh = SFX_CH_FIRST + (ch - SFX_CH_FIRST + 1) % (SFX_CH_LAST - SFX_CH_FIRST + 1);

    ndspChnWaveBufClear(ch);
    ndspChnReset(ch);
    ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
    ndspChnSetRate(ch, sfx[s].rate * sfx[s].pitch);
    ndspChnSetFormat(ch, NDSP_FORMAT_MONO_PCM16);
    float mix[12] = { 0 };
    mix[0] = mix[1] = SFX_INFO[s].gain * sfxVolume;
    ndspChnSetMix(ch, mix);
    memset(&sfxBuf[ch], 0, sizeof sfxBuf[ch]);
    sfxBuf[ch].data_vaddr = sfx[s].data;
    sfxBuf[ch].nsamples = sfx[s].samples;
    ndspChnWaveBufAdd(ch, &sfxBuf[ch]);
    chanSnd[ch] = s;
}

void sfx_play_pitch(Sfx s, float pitch) {
    if (s < 0 || s >= SND_COUNT) return;
    sfx[s].pitch = pitch;
    sfx_play(s, false, false);
}

void sfx_stop(Sfx s) {
    if (!audioOk) return;
    for (int c = SFX_CH_FIRST; c <= SFX_CH_LAST; c++)
        if (chanSnd[c] == (int)s && ndspChnIsPlaying(c)) ndspChnWaveBufClear(c);
}

void sfx_set_volume(int v) { sfxVolume = v / 100.0f; }

// ---------------------------------------------------------------- radio track list
// The 14 COWHOP RADIO tracks (romfs, OGG) followed by your own songs from MUSIC_DIR on the SD
// card (.ogg / .mp3 / .wav, sorted by name). OGG needs Tremor and MP3 needs mpg123; a format
// the build can't decode isn't listed.
#define MUSIC_DIR "sdmc:/3ds/cowhop/music"
#define MAX_TRACKS 256
enum { TRK_OGG, TRK_WAV, TRK_MP3 };
typedef struct { char path[200]; char name[56]; u8 kind; bool sd, bad; } Track;
static Track* tracks;
static int trackCount, sdCount;
#ifdef HAVE_TREMOR
static const char* BUILTIN_NAMES[14] = {
    "4:20 of lofi", "diving for gold", "it's all cowbelly", "420 Coins", "at 50 the beat hits",
    "crab rave", "elevator falls", "gone fishin", "minecraft farm", "mmmmmmmmmmmm",
    "pallet town", "peaceful ride", "up", "wait for 48" };
#endif

static bool has_ext(const char* f, const char* ext) {
    size_t n = strlen(f), e = strlen(ext);
    return n > e && !strcasecmp(f + n - e, ext);
}
// file name -> display name: no extension, '_' -> ' ', anything outside the game font -> '?'
static void display_name(const char* file, char* out, int size) {
    int o = 0;
    for (const unsigned char* p = (const unsigned char*)file; *p && o < size - 1; p++) {
        if (*p == '.' && strchr((const char*)p + 1, '.') == NULL) break;   // last dot: extension
        if (*p >= 0x80) {   // one '?' per UTF-8 character
            if ((*p & 0xC0) != 0x80) out[o++] = '?';
            continue;
        }
        out[o++] = *p == '_' ? ' ' : (*p < 32 || *p > 126) ? '?' : *p;
    }
    out[o] = 0;
}
static int track_cmp(const void* a, const void* b) { return strcasecmp(((const Track*)a)->name, ((const Track*)b)->name); }

static void scan_tracks(void) {
    tracks = calloc(MAX_TRACKS, sizeof *tracks);
    if (!tracks) return;
    mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/cowhop", 0777); mkdir(MUSIC_DIR, 0777);   // so you can find it
#ifdef HAVE_TREMOR
    for (int i = 0; i < 14; i++) {
        Track* t = &tracks[trackCount++];
        snprintf(t->path, sizeof t->path, "romfs:/music/music%d.ogg", i);
        snprintf(t->name, sizeof t->name, "%s", BUILTIN_NAMES[i]);
        t->kind = TRK_OGG;
    }
#endif
    int first = trackCount;
    DIR* d = opendir(MUSIC_DIR);
    if (d) {
        struct dirent* e;
        while ((e = readdir(d)) && trackCount < MAX_TRACKS) {
            bool ogg = has_ext(e->d_name, ".ogg"), wav = has_ext(e->d_name, ".wav"), mp3 = has_ext(e->d_name, ".mp3");
#ifndef HAVE_TREMOR
            ogg = false;
#endif
#ifndef HAVE_MPG123
            mp3 = false;
#endif
            if (!ogg && !wav && !mp3) continue;
            Track* t = &tracks[trackCount];
            if (snprintf(t->path, sizeof t->path, "%s/%s", MUSIC_DIR, e->d_name) >= (int)sizeof t->path) continue;
            display_name(e->d_name, t->name, sizeof t->name);
            t->kind = ogg ? TRK_OGG : mp3 ? TRK_MP3 : TRK_WAV; t->sd = true;
            trackCount++;
        }
        closedir(d);
    }
    sdCount = trackCount - first;
    qsort(tracks + first, sdCount, sizeof *tracks, track_cmp);
}
int music_track_count(void) { return trackCount; }
int music_sd_count(void) { return sdCount; }
int music_station_first(int st) { return st ? trackCount - sdCount : 0; }
int music_station_count(int st) { return st ? sdCount : trackCount - sdCount; }
const char* music_track_name(int i) { return i >= 0 && i < trackCount ? tracks[i].name : ""; }
bool music_track_sd(int i) { return i >= 0 && i < trackCount && tracks[i].sd; }
bool music_track_ok(int i) { return i >= 0 && i < trackCount && !tracks[i].bad; }

// ---------------------------------------------------------------- music streaming
// One thread fills 6 PCM16 buffers on channel 0; OGG decoded by Tremor, MP3 by mpg123, WAV read as it is.
#define MUSIC_BUFS 6   // ~0.55 s queued at 44.1 kHz: rides out SD-card and CPU hiccups
#define MUSIC_FRAMES 4096
static ndspWaveBuf musBuf[MUSIC_BUFS];
static s16* musData[MUSIC_BUFS];
#ifdef HAVE_TREMOR
static OggVorbis_File vf;
#endif
#ifdef HAVE_MPG123
static mpg123_handle* mh;
#endif
static FILE* wavF;
static u32 wavLeft;
static bool streamOpen;
static int streamKind, musChannels = 2;
static volatile int curTrack = -1, reqTrack = -1;
static volatile bool finished, quitThread;
static LightLock lock;
static Thread thread;
static float musicVolume = 0.3f;

static void stream_close(void) {
    if (!streamOpen) return;
#ifdef HAVE_TREMOR
    if (streamKind == TRK_OGG) ov_clear(&vf);
#endif
    if (streamKind == TRK_WAV && wavF) { fclose(wavF); wavF = NULL; }
#ifdef HAVE_MPG123
    if (streamKind == TRK_MP3 && mh) mpg123_close(mh);
#endif
    streamOpen = false;
}
// PCM16 WAV: find "fmt " and "data", leave the file at the first sample
static bool wav_open(const char* path, u32* rate) {
    wavF = fopen(path, "rb");
    if (!wavF) return false;
    char id[4]; u32 size; u16 fmt = 0, ch = 0, bits = 0;
    if (fread(id, 1, 4, wavF) != 4 || memcmp(id, "RIFF", 4) || fread(&size, 4, 1, wavF) != 1 ||
        fread(id, 1, 4, wavF) != 4 || memcmp(id, "WAVE", 4)) goto fail;
    while (fread(id, 1, 4, wavF) == 4 && fread(&size, 4, 1, wavF) == 1) {
        if (!memcmp(id, "fmt ", 4)) {
            long next = ftell(wavF) + size + (size & 1);
            if (fread(&fmt, 2, 1, wavF) != 1 || fread(&ch, 2, 1, wavF) != 1 || fread(rate, 4, 1, wavF) != 1 ||
                fseek(wavF, 6, SEEK_CUR) || fread(&bits, 2, 1, wavF) != 1) goto fail;
            fseek(wavF, next, SEEK_SET);
        } else if (!memcmp(id, "data", 4)) {
            if (fmt != 1 || bits != 16 || ch < 1 || ch > 2) goto fail;   // PCM 16-bit mono/stereo only
            musChannels = ch; wavLeft = size;
            return true;
        } else fseek(wavF, size + (size & 1), SEEK_CUR);
    }
fail:
    fclose(wavF); wavF = NULL;
    return false;
}
static void music_open(int track) {
    stream_close();
    ndspChnWaveBufClear(MUSIC_CH);
    for (int i = 0; i < MUSIC_BUFS; i++) musBuf[i].status = NDSP_WBUF_FREE;
    curTrack = track; finished = false;
    if (track < 0 || track >= trackCount) return;
    Track* t = &tracks[track];
    u32 rate = 44100;
    bool ok = false;
    if (t->kind == TRK_WAV) ok = wav_open(t->path, &rate);
#ifdef HAVE_MPG123
    else if (t->kind == TRK_MP3) {   // decode to signed 16-bit at the file's own rate
        long r; int ch, enc;
        if (mh && mpg123_open(mh, t->path) == MPG123_OK) {
            if (mpg123_getformat(mh, &r, &ch, &enc) == MPG123_OK && (ch == 1 || ch == 2)) {
                mpg123_format_none(mh);
                mpg123_format(mh, r, ch, MPG123_ENC_SIGNED_16);
                rate = (u32)r; musChannels = ch; ok = true;
            } else mpg123_close(mh);
        }
    }
#endif
#ifdef HAVE_TREMOR
    else if (t->kind == TRK_OGG) {
        FILE* f = fopen(t->path, "rb");
        if (f && ov_open(f, &vf, NULL, 0) == 0) {   // vf owns f now
            vorbis_info* info = ov_info(&vf, -1);
            musChannels = info->channels; rate = info->rate;
            ok = musChannels == 1 || musChannels == 2;
            if (!ok) ov_clear(&vf);
        } else if (f) fclose(f);
    }
#endif
    if (!ok) { t->bad = true; finished = true; return; }   // unreadable: the radio moves on
    streamOpen = true; streamKind = t->kind;
    ndspChnReset(MUSIC_CH);
    ndspChnSetInterp(MUSIC_CH, NDSP_INTERP_POLYPHASE);
    ndspChnSetRate(MUSIC_CH, rate);
    ndspChnSetFormat(MUSIC_CH, musChannels == 2 ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
    float mix[12] = { 0 }; mix[0] = mix[1] = musicVolume;
    ndspChnSetMix(MUSIC_CH, mix);
}

// fill one buffer; false at end of track
static bool music_fill(int i) {
    int frameBytes = 2 * musChannels, want = MUSIC_FRAMES * frameBytes, got = 0;
    char* out = (char*)musData[i];
    if (streamKind == TRK_WAV) {
        u32 n = wavLeft < (u32)want ? wavLeft : (u32)want;
        n -= n % frameBytes;
        got = (int)fread(out, 1, n, wavF);
        got -= got % frameBytes;
        wavLeft = got > 0 ? wavLeft - got : 0;
    }
#ifdef HAVE_MPG123
    else if (streamKind == TRK_MP3) {
        while (got < want) {
            size_t done = 0;
            int r = mpg123_read(mh, (void*)(out + got), want - got, &done);
            got += (int)done;
            if (r == MPG123_NEW_FORMAT) continue;
            if (r != MPG123_OK) break;   // MPG123_DONE or an error: end of track
        }
        got -= got % frameBytes;
    }
#endif
#ifdef HAVE_TREMOR
    else if (streamKind == TRK_OGG) {
        int section;
        while (got < want) {
            long n = ov_read(&vf, out + got, want - got, &section);
            if (n <= 0) break;   // 0 = end, <0 = stream hiccup: treat as end
            got += n;
        }
    }
#endif
    if (got <= 0) return false;
    musBuf[i].nsamples = got / frameBytes;
    DSP_FlushDataCache(musData[i], got);
    ndspChnWaveBufAdd(MUSIC_CH, &musBuf[i]);
    return true;
}

static void music_thread(void* arg) {
    (void)arg;
    while (!quitThread) {
        LightLock_Lock(&lock);
        if (reqTrack >= 0) { music_open(reqTrack); reqTrack = -1; }
        else if (reqTrack == -2) {   // music_stop
            stream_close(); ndspChnWaveBufClear(MUSIC_CH);
            for (int i = 0; i < MUSIC_BUFS; i++) musBuf[i].status = NDSP_WBUF_FREE;
            curTrack = -1; finished = false; reqTrack = -1;
        }
        if (streamOpen) {
            for (int i = 0; i < MUSIC_BUFS; i++) {
                if (musBuf[i].status != NDSP_WBUF_FREE && musBuf[i].status != NDSP_WBUF_DONE) continue;
                if (!music_fill(i)) { stream_close(); break; }   // end: let the queued buffers finish
            }
        } else if (curTrack >= 0 && !finished && !ndspChnIsPlaying(MUSIC_CH)) {
            finished = true;
        }
        LightLock_Unlock(&lock);
        svcSleepThread(5 * 1000000LL);
    }
}

void music_play(int track) {
    if (!audioOk || track < 0 || track >= trackCount) return;
    LightLock_Lock(&lock);
    reqTrack = track; curTrack = track; finished = false;
    LightLock_Unlock(&lock);
}
void music_stop(void) {
    if (!audioOk) return;
    LightLock_Lock(&lock);
    reqTrack = -2; curTrack = -1; finished = false;
    LightLock_Unlock(&lock);
}
int  music_current(void) { return curTrack; }
bool music_finished(void) { return finished; }
void music_set_volume(int v) {
    musicVolume = v / 100.0f;
    if (!audioOk) return;
    float mix[12] = { 0 }; mix[0] = mix[1] = musicVolume;
    ndspChnSetMix(MUSIC_CH, mix);
}

// ---------------------------------------------------------------- init / exit
bool audio_init(void) {
#ifdef HAVE_MPG123
    if (mpg123_init() == MPG123_OK) mh = mpg123_new(NULL, NULL);
#endif
    scan_tracks();   // the radio list exists even if the DSP can't start
    if (R_FAILED(ndspInit())) { audioOk = false; return false; }
    audioOk = true;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    for (int i = 0; i < SND_COUNT; i++) {
        char path[64]; snprintf(path, sizeof path, "romfs:/sfx/%s.wav", SFX_INFO[i].file);
        load_wav(path, &sfx[i]);
    }
    for (int i = 0; i < 24; i++) chanSnd[i] = -1;
    for (int i = 0; i < MUSIC_BUFS; i++) {
        musData[i] = linearAlloc(MUSIC_FRAMES * 2 * 2);
        memset(&musBuf[i], 0, sizeof musBuf[i]);
        musBuf[i].data_vaddr = musData[i];
    }
    LightLock_Init(&lock);
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    quitThread = false;
    // slightly higher priority than the game loop so the music never starves
    thread = threadCreate(music_thread, NULL, 64 * 1024, prio - 1, -2, false);
    return true;
}

void audio_exit(void) {
    if (!audioOk) return;
    quitThread = true;
    if (thread) { threadJoin(thread, U64_MAX); threadFree(thread); }
    stream_close();
#ifdef HAVE_MPG123
    if (mh) { mpg123_delete(mh); mh = NULL; }
    mpg123_exit();
#endif
    ndspChnWaveBufClear(MUSIC_CH);
    for (int i = 0; i < MUSIC_BUFS; i++) if (musData[i]) linearFree(musData[i]);
    for (int i = 0; i < SND_COUNT; i++) if (sfx[i].data) linearFree(sfx[i].data);
    ndspExit();
    audioOk = false;
}
