// Audio: mixer software su waveOut; effetti e musiche sintetizzati all'avvio.
#pragma once

enum Sfx {
    SFX_SWING, SFX_SWING_HEAVY, SFX_HIT, SFX_HIT_HEAVY, SFX_BLOCK, SFX_PARRY, SFX_ROLL, SFX_STEP,
    SFX_HEAL, SFX_HURT, SFX_DEATH, SFX_ROAR, SFX_BELL, SFX_FIRE, SFX_UI_MOVE, SFX_UI_OK,
    SFX_REST, SFX_ECHO, SFX_CAST, SFX_BOOM, SFX_LEVELUP, SFX_VICTORY, SFX_COUNT
};
enum Music { MUS_NONE, MUS_TITLE, MUS_MOOR, MUS_ABBEY, MUS_CITADEL, MUS_BOSS, MUS_FINAL, MUS_DAWN, MUS_COUNT };

namespace audio {
bool init();          // se fallisce, il gioco resta muto
void shutdown();
void play(Sfx s, float volume = 1.0f, float pan = 0.0f, float pitch = 1.0f);
void music(Music m);  // dissolvenza incrociata
void setVolumes(float master, float mus, float sfx);
}
