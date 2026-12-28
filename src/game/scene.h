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
void drawHud(Game& g, Renderer& r);
