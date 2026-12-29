// Gli effetti visti: particelle, fiamme, scie delle lame, lucciole, riflessi dei lumi sull'Arno.
#pragma once
#include "game.h"
#include "../render/renderer.h"

void drawParticles(const Game& g, Renderer& r, const Camera& cam);
// Un fuoco in piedi su 'base': lingue, alone, faville e fumo, tutto funzione del tempo (nessuno stato).
void drawFlame(Renderer& r, const Vec3& base, float width, float height, const Vec3& color, float time, float seed, float strength = 1.0f,
               int embers = 0, bool smoke = false);
void drawTrails(const Game& g, Renderer& r, float alpha);
void drawFireflies(const Game& g, Renderer& r, const Vec3& focus);
void drawReflections(const Game& g, Renderer& r, const Camera& cam);
