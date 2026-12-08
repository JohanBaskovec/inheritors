#ifndef INH_SFX_H
#define INH_SFX_H

#include <stdbool.h>

/* Sounds, synthesized as the TypeScript game's Web Audio ones are: no files. */
typedef enum {
    SND_TAP,
    SND_UNDO,
    SND_CHOOSE,
    SND_ERROR,
    SND_BUILD,
    SND_UPGRADE,
    SND_ROAD,
    SND_DEMOLISH,
    SND_COINS,
    SND_TURN,
    SND_CARD,
    SND_DEATH,
    SND_BIRTH,
    SND_GAVEL,
    SND_WAR,
    SND_RECRUIT,
    SND_PEACE,
    SND_CHOP,
    SND_BURN,
    SND_GROW,
    SND_ORGAN,
    SND_OVERGROW,
    SND_STORM,
    SND_WHISPER,
    SND_HEARTBEAT,
    SND_ROBOT,
    SND_GOAL,
    SND_GAMEOVER,
    SND_COUNT
} SoundId;

/* Sound and vibration can be turned off; both start on. */
typedef struct {
    bool sound, vibration;
} FeelSettings;
extern FeelSettings feel_settings;

/* Audio starts on the first tap (browsers allow no sooner). */
void sfx_unlock(void);
/* Plays a sound now, or `delay` seconds from now. The same sound twice within 60 ms is one. */
void sfx_play(SoundId id, float delay);
/* A vibration pattern in milliseconds, on and off in turn, where the device has one. */
void sfx_vibrate(const int *pattern, int n);
void sfx_quit(void);

#endif
