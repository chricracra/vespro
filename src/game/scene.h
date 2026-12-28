// Trasforma lo stato del gioco in chiamate al renderer (scena 3D e interfaccia).
#pragma once
#include "game.h"

void drawFrame(Game& g, Renderer& r, float alpha, float dt);
// Passa al renderer la geometria ferma: muri, pezzi ripetuti ed erba.
void uploadWorld(Renderer& r, const World& w);
// Carica i personaggi scolpiti da assets\chars (se ci sono); 'progress' va da 0 a 1.
void loadCharacters(Renderer& r, const std::wstring& assetDir, const std::function<void(float)>& progress = {});
// Solo per le misure di costo: veste tutti con la mesh del Vegliante.
void dressEveryoneForBenchmark();
// Solo per le prove: impone a tutti i corpi una clip registrata a un certo istante (nome vuoto: si torna normali).
void forceClip(const char* name, float time);
// Per --test, senza scheda video: carica movimenti e corporature, e misura di quanto la punta dell'arma
// disegnata si scosta da quella che colpisce (metri; -1 se mancano i movimenti).
bool loadMotion(const std::wstring& assetDir);
float weaponDrift(const Actor& a, float time);
void drawHud(Game& g, Renderer& r);
