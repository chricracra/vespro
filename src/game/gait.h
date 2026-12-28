// Camminata e corsa registrate da persone vere (archivio di motion capture della Carnegie Mellon).
// Servono solo al disegno: la simulazione, i colpi e le collisioni non le conoscono.
#pragma once
#include <string>
#include "anim.h"

// Legge assets\anim\walk.bvh e run.bvh; falso se mancano (restano i passi calcolati).
bool loadGait(const std::wstring& assetDir);
bool gaitReady();
// Porta la posa (calcolata senza passi) verso quella registrata. 'phase' e il walkPhase del personaggio,
// 'speed' in m/s. Il braccio armato o con lo scudo tiene la sua guardia e dondola appena.
void applyGait(Pose& pose, float phase, float speed, bool armed, bool shield, bool blocking, bool crouching, float weight, float maxKnee = 180.0f);
