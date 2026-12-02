// Cowhop 3DS - audio: sound effects (ndsp, PCM16 from romfs:/sfx) and the COWHOP RADIO:
// the game's 14 tracks (romfs:/music, OGG via Tremor) + your songs from sdmc:/3ds/cowhop/music.
#pragma once
#include <stdbool.h>

// sound effects (gain = scrSetAudio's per-sound gain in the original)
typedef enum {
    SND_ACHIEVEMENT, SND_SKILL, SND_COIN, SND_PLAYER_HIT, SND_LAND, SND_ENEMY_HIT,
    SND_CLOUD_ACTIVATE, SND_JUMP, SND_POP, SND_ACTIVATE_SECRET, SND_ERROR, SND_FART,
    SND_NUKE, SND_BULLET, SND_BCOIN, SND_ROCKET, SND_JK47, SND_COUNT
} Sfx;

bool audio_init(void);   // false if the DSP can't start (no dspfirm.cdc dumped)
void audio_exit(void);

// playSFX(snd, low, high): low -> pitch 0.9/1/1.1, high -> 1.9/2/2.1, otherwise the
// sound keeps the pitch it was last given (GameMaker sets pitch on the sound asset)
void sfx_play(Sfx s, bool low, bool high);
void sfx_play_pitch(Sfx s, float pitch);   // audio_sound_pitch + audio_play_sound
void sfx_stop(Sfx s);
void sfx_set_volume(int vol0to100);

// radio tracks: 0..13 the original ones (only with Tremor), then the SD card songs by name
int  music_track_count(void);
int  music_sd_count(void);
// stations: 0 = COWHOP RADIO (the game's tracks), 1 = PERSONAL RADIO (your SD card songs)
int  music_station_first(int station);
int  music_station_count(int station);
const char* music_track_name(int track);
bool music_track_sd(int track);
bool music_track_ok(int track);      // false once a file turned out unreadable

void music_play(int track);          // starts a track from the beginning
void music_stop(void);
int  music_current(void);            // -1 if nothing is playing
bool music_finished(void);           // track reached its end since last music_play
void music_set_volume(int vol0to100);
