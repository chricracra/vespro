# Prepara le texture dipinte dello stile a cartone (assets\textures_dipinte). I risultati stanno nella repository:
# lo script serve solo a rifarle. Alcune partono dal pacchetto CC0 "aiboom anime cel" (generato con un'AI), le altre
# sono disegnate da zero qui sotto.
#   -Cache <cartella>   dove tenere gli archivi scaricati (predefinita: la cartella temporanea di Windows)
#   -Solo a,b           rifa solo le texture indicate
param([string]$Cache, [string]$Solo)
$only = @($Solo -split ',' | Where-Object { $_ })
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$photos = Join-Path $root 'assets\textures'
$out = Join-Path $root 'assets\textures_dipinte'
if (-not $Cache) { $Cache = Join-Path ([IO.Path]::GetTempPath()) 'vespro-dipinte' }
Add-Type -AssemblyName System.Drawing, System.IO.Compression.FileSystem

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

public static class Paint {
    public const int N = 2048;

    public class Tex {
        public float[] R = new float[N * N], G = new float[N * N], B = new float[N * N];   // colore sRGB 0..1
        public float[] H = new float[N * N], Rough = new float[N * N];
        public float[] M = new float[N * N];                                               // pennellate (moltiplicatore)
        public float[] Nx, Ny;                                                             // normali gia pronte (pacchetto)
        public Tex() { for (int i = 0; i < N * N; i++) { M[i] = 1; H[i] = 0.5f; Rough[i] = 0.85f; } }
    }
    public struct Col {
        public float r, g, b;
        public Col(int R, int G, int B) { r = R / 255f; g = G / 255f; b = B / 255f; }
    }

    // ---------------------------------------------------------------- rumore che si ripete con la texture
    static float Hash(int x, int y, int s) {
        unchecked {
            int h = x * 374761393 + y * 668265263 + s * 1274126177;
            h = (h ^ (h >> 13)) * 1103515245;
            h ^= h >> 16;
            return (h & 0x7fffffff) / 2147483647f;
        }
    }
    static int Mod(int a, int m) { int r = a % m; return r < 0 ? r + m : r; }
    static float Value(float u, float v, int px, int py, int seed) {
        float x = u * px, y = v * py;
        int xi = (int)Math.Floor(x), yi = (int)Math.Floor(y);
        float fx = x - xi, fy = y - yi;
        fx = fx * fx * (3 - 2 * fx);
        fy = fy * fy * (3 - 2 * fy);
        int x0 = Mod(xi, px), x1 = Mod(xi + 1, px), y0 = Mod(yi, py), y1 = Mod(yi + 1, py);
        float a = Hash(x0, y0, seed), b = Hash(x1, y0, seed), c = Hash(x0, y1, seed), d = Hash(x1, y1, seed);
        float top = a + (b - a) * fx, low = c + (d - c) * fx;
        return top + (low - top) * fy;
    }
    static float Fbm(float u, float v, int p, int octaves, int seed) {
        float s = 0, a = 0.5f, total = 0;
        for (int o = 0; o < octaves; o++) { s += Value(u, v, p << o, p << o, seed + o * 17) * a; total += a; a *= 0.55f; }
        return s / total;
    }
    static float Sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
    static float Smooth(float a, float b, float x) { float t = Sat((x - a) / (b - a)); return t * t * (3 - 2 * t); }
    static float Lerp(float a, float b, float t) { return a + (b - a) * t; }
    static void Set(Tex t, int i, Col c, float k) { t.R[i] = c.r * k; t.G[i] = c.g * k; t.B[i] = c.b * k; }
    static void Mix(Tex t, int i, Col c, float a) { t.R[i] = Lerp(t.R[i], c.r, a); t.G[i] = Lerp(t.G[i], c.g, a); t.B[i] = Lerp(t.B[i], c.b, a); }

    // ---------------------------------------------------------------- pennelli
    // Tratto dritto con le punte sottili; avvolge ai bordi. f(indice, copertura 0..1, lato -1..1)
    static void Stroke(float cx, float cy, float len, float wid, float angle, Action<int, float, float> f) {
        float dx = (float)Math.Cos(angle), dy = (float)Math.Sin(angle);
        int rx = (int)(Math.Abs(dx) * len * 0.5f + wid + 2), ry = (int)(Math.Abs(dy) * len * 0.5f + wid + 2);
        for (int y = (int)cy - ry; y <= (int)cy + ry; y++)
            for (int x = (int)cx - rx; x <= (int)cx + rx; x++) {
                float px = x - cx, py = y - cy;
                float along = px * dx + py * dy, side = -px * dy + py * dx;
                float t = along / (len * 0.5f);
                if (t < -1 || t > 1) continue;
                float half = wid * 0.5f * (1 - t * t * 0.75f);
                float cover = Sat((half - Math.Abs(side)) * 0.7f + 0.5f);
                if (cover > 0) f(Mod(y, N) * N + Mod(x, N), cover, side / Math.Max(half, 0.5f));
            }
    }
    // Pennellate chiare e scure: solo il moltiplicatore.
    static void Brush(Tex t, int seed, int count, float len0, float len1, float wid0, float wid1, float angle, float jitter, float amount) {
        var r = new Random(seed);
        for (int k = 0; k < count; k++) {
            float d = (float)(r.NextDouble() * 2 - 1) * amount;
            float len = Lerp(len0, len1, (float)r.NextDouble()), wid = Lerp(wid0, wid1, (float)r.NextDouble());
            float a = angle + (float)(r.NextDouble() * 2 - 1) * jitter;
            Stroke((float)r.NextDouble() * N, (float)r.NextDouble() * N, len, wid, a, (i, c, s) => { t.M[i] *= 1 + d * c * 0.8f; });
        }
    }
    static void Line(Tex t, float x0, float y0, float x1, float y1, float wid, Col col, float alpha, float depth) {
        float dx = x1 - x0, dy = y1 - y0, l = (float)Math.Sqrt(dx * dx + dy * dy);
        if (l < 0.5f) return;
        Stroke((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, l * 1.25f, wid, (float)Math.Atan2(dy, dx), (i, c, s) => {
            Mix(t, i, col, c * alpha);
            t.H[i] -= depth * c;
        });
    }
    // Crepa: cammino a caso, scura, con un filo chiaro sotto.
    static void Crack(Tex t, Random r, float x, float y, float angle, int steps, float step, float wid, Col ink, Col light) {
        for (int k = 0; k < steps; k++) {
            angle += (float)(r.NextDouble() - 0.5) * 1.1f;
            float nx = x + (float)Math.Cos(angle) * step, ny = y + (float)Math.Sin(angle) * step;
            float w = wid * (1 - 0.7f * k / steps);
            Line(t, x, y + w, nx, ny + w, w * 0.8f, light, 0.45f, 0);
            Line(t, x, y, nx, ny, w, ink, 0.85f, 0.12f);
            x = nx; y = ny;
        }
    }
    // ---------------------------------------------------------------- pietre squadrate in corsi (lastre, conci di marmo)
    class Layout {
        public int[] Id = new int[N * N];
        public float[] Edge = new float[N * N];     // distanza dal bordo della pietra, in punti
        public sbyte[] Side = new sbyte[N * N];     // 0 sopra, 1 sinistra (in luce); 2 sotto, 3 destra (in ombra)
        public int Count;
        public List<float[]> Boxes = new List<float[]>();   // x0, y0, x1, y1
    }
    static Layout Courses(int seed, int rows, float vary, float wide0, float wide1, float warp, float round) {
        var r = new Random(seed);
        var L = new Layout();
        var heights = new float[rows];
        float total = 0;
        for (int i = 0; i < rows; i++) { heights[i] = 1 + (float)(r.NextDouble() * 2 - 1) * vary; total += heights[i]; }
        var top = new float[rows + 1];
        for (int i = 0; i < rows; i++) top[i + 1] = top[i] + heights[i] * N / total;
        var cuts = new List<float>[rows];
        var first = new int[rows];
        for (int i = 0; i < rows; i++) {
            float h = top[i + 1] - top[i];
            var w = new List<float>();
            float sum = 0;
            while (sum < N) { float v = h * Lerp(wide0, wide1, (float)r.NextDouble()); w.Add(v); sum += v; }
            if (w.Count > 2 && sum - N > w[w.Count - 1] * 0.55f) { sum -= w[w.Count - 1]; w.RemoveAt(w.Count - 1); }
            var list = new List<float>();
            float at = (float)r.NextDouble() * N, k = N / sum;
            foreach (var v in w) { list.Add(at); at += v * k; }
            list.Add(at);
            cuts[i] = list;
            first[i] = L.Boxes.Count;
            for (int j = 0; j < w.Count; j++) L.Boxes.Add(new float[] { list[j], top[i], list[j + 1], top[i + 1] });
        }
        L.Count = L.Boxes.Count;
        Parallel.For(0, N, y => {
            for (int x = 0; x < N; x++) {
                float u = (float)x / N, v = (float)y / N;
                float wx = x + (Fbm(u, v, 24, 3, seed + 5) - 0.5f) * warp * 2, wy = y + (Fbm(u, v, 24, 3, seed + 9) - 0.5f) * warp * 2;
                float yy = wy % N; if (yy < 0) yy += N;
                int row = 0;
                while (row < rows - 1 && yy >= top[row + 1]) row++;
                var list = cuts[row];
                float start = list[0], xx = (wx - start) % N; if (xx < 0) xx += N;
                xx += start;
                int b = 0;
                while (b < list.Count - 2 && xx >= list[b + 1]) b++;
                float dl = xx - list[b], dr = list[b + 1] - xx, dt = yy - top[row], db = top[row + 1] - yy;
                float ex = Math.Min(dl, dr), ey = Math.Min(dt, db), d = Math.Min(ex, ey);
                if (ex < round && ey < round) d = round - (float)Math.Sqrt((round - ex) * (round - ex) + (round - ey) * (round - ey));
                int i = y * N + x;
                L.Id[i] = first[row] + b;
                L.Edge[i] = d;
                L.Side[i] = (sbyte)(ex < ey ? (dl < dr ? 1 : 3) : (dt < db ? 0 : 2));
            }
        });
        return L;
    }
    // Dipinge le pietre di un disegno: corpo, filo d'inchiostro, luce sopra e a sinistra, ombra sotto e a destra.
    static void Stones(Tex t, Layout L, int seed, Col[] palette, Col joint, float jointW, float bevel, float spread, float tintSpread) {
        var r = new Random(seed);
        var baseCol = new Col[L.Count];
        var tone = new float[L.Count];
        for (int k = 0; k < L.Count; k++) {
            baseCol[k] = palette[r.Next(palette.Length)];
            tone[k] = 1 + (float)(r.NextDouble() * 2 - 1) * spread;
            float warm = (float)(r.NextDouble() * 2 - 1) * tintSpread;
            baseCol[k].r *= 1 + warm; baseCol[k].b *= 1 - warm;
        }
        Parallel.For(0, N * N, i => {
            float d = L.Edge[i];
            int x = i % N, y = i / N;
            if (d < jointW) {
                float g = 0.85f + 0.3f * Fbm((float)x / N, (float)y / N, 64, 3, seed + 3);
                Set(t, i, joint, g);
                t.H[i] = 0.12f;
                t.Rough[i] = 0.95f;
                return;
            }
            float k = tone[L.Id[i]] * t.M[i];
            float ramp = Smooth(jointW, jointW + bevel, d);
            bool lit = L.Side[i] < 2;
            float edge = 1 - ramp;
            k *= 1 + edge * (lit ? 0.30f : -0.26f);
            if (d < jointW + 3.5f) k *= 0.62f;
            Set(t, i, baseCol[L.Id[i]], k);
            t.H[i] = 0.42f + 0.45f * ramp + (Fbm((float)x / N, (float)y / N, 20, 4, seed + 11) - 0.5f) * 0.18f;
        });
    }
    static void Moss(Tex t, Layout L, int seed, Col col, float jointW, float from) {
        Parallel.For(0, N * N, i => {
            int x = i % N, y = i / N;
            float n = Fbm((float)x / N, (float)y / N, 9, 4, seed);
            float a = Smooth(from, from + 0.07f, n) * Smooth(jointW + 16, jointW - 2, L.Edge[i] + (Fbm((float)x / N, (float)y / N, 96, 2, seed + 1) - 0.5f) * 22);
            if (a > 0) { Mix(t, i, col, a); t.H[i] = Math.Max(t.H[i], 0.3f * a); }
        });
    }
    static void CrackStones(Tex t, Layout L, int seed, float share, Col ink, Col light, float wid) {
        var r = new Random(seed);
        foreach (var b in L.Boxes) {
            if (r.NextDouble() > share) continue;
            float w = b[2] - b[0], h = b[3] - b[1];
            bool fromTop = r.NextDouble() < 0.5;
            float x = b[0] + w * (0.2f + 0.6f * (float)r.NextDouble()), y = fromTop ? b[1] + 22 : b[3] - 22;
            float angle = (fromTop ? 1.57f : -1.57f) + (float)(r.NextDouble() - 0.5);
            Crack(t, r, x, y, angle, 6, h * 0.085f, wid, ink, light);
        }
    }
    static void Speckle(Tex t, int seed, int count, float size0, float size1, float amount) {
        var r = new Random(seed);
        for (int k = 0; k < count; k++) {
            float s = Lerp(size0, size1, (float)r.NextDouble()), d = (float)(r.NextDouble() * 2 - 1) * amount;
            Stroke((float)r.NextDouble() * N, (float)r.NextDouble() * N, s * 1.4f, s, (float)r.NextDouble() * 3.14f, (i, c, side) => { t.M[i] *= 1 + d * c; });
        }
    }

    // ---------------------------------------------------------------- le texture disegnate
    public static Tex Marmo() {
        var t = new Tex();
        Brush(t, 1, 2600, 70, 260, 14, 46, 0.45f, 0.35f, 0.045f);
        var L = Courses(2, 4, 0.0f, 1.3f, 2.3f, 3.0f, 8);
        Stones(t, L, 3, new[] { new Col(232, 229, 220), new Col(226, 224, 218), new Col(236, 230, 214), new Col(218, 220, 220) },
               new Col(128, 122, 112), 4.0f, 15, 0.05f, 0.012f);
        // venature grigie, sottili, che cambiano a ogni concio
        Parallel.For(0, N * N, i => {
            if (L.Edge[i] < 6) return;
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float shift = (L.Id[i] * 0.3819f) % 1.0f;
            float wu = u + shift + (Fbm(u, v, 6, 5, 71) - 0.5f) * 0.35f, wv = v + shift + (Fbm(u, v, 6, 5, 72) - 0.5f) * 0.35f;
            float n = Value(wu * 0.7f + wv * 0.7f, wv - wu * 0.3f, 7, 5, 73);
            float vein = Smooth(0.030f, 0.0f, Math.Abs(n - 0.5f)) * Smooth(0.40f, 0.62f, Fbm(u, v, 5, 3, 74));
            float cloud = Smooth(0.50f, 0.80f, Fbm(wu, wv, 4, 4, 75));
            Mix(t, i, new Col(182, 186, 196), cloud * 0.30f);
            Mix(t, i, new Col(126, 130, 144), vein * 0.55f);
        });
        for (int i = 0; i < N * N; i++) t.Rough[i] = L.Edge[i] < 4 ? 0.9f : 0.45f;
        return t;
    }
    public static Tex Lastroni() {
        var t = new Tex();
        Brush(t, 11, 5200, 40, 190, 10, 34, -0.55f, 0.45f, 0.11f);
        Speckle(t, 12, 5000, 3, 11, 0.22f);
        var L = Courses(13, 4, 0.14f, 1.1f, 2.1f, 9.0f, 34);
        var ink = new Col(56, 47, 42);
        Stones(t, L, 14, new[] { new Col(156, 146, 132), new Col(140, 134, 126), new Col(172, 158, 138), new Col(128, 126, 126), new Col(162, 144, 126) },
               ink, 9, 30, 0.10f, 0.03f);
        CrackStones(t, L, 15, 0.45f, ink, new Col(206, 196, 178), 6);
        Moss(t, L, 16, new Col(88, 92, 58), 9, 0.65f);
        return t;
    }
    public static Tex Selciato() {
        var t = new Tex();
        Brush(t, 21, 5200, 30, 150, 8, 28, 0.6f, 0.6f, 0.12f);
        Speckle(t, 22, 7000, 3, 10, 0.25f);
        var L = Courses(23, 6, 0.18f, 0.9f, 1.8f, 13.0f, 46);
        var ink = new Col(46, 42, 42);
        Stones(t, L, 24, new[] { new Col(120, 122, 128), new Col(136, 134, 132), new Col(106, 110, 120), new Col(146, 138, 128), new Col(126, 120, 118) },
               ink, 10, 34, 0.13f, 0.035f);
        CrackStones(t, L, 25, 0.22f, ink, new Col(184, 182, 176), 5);
        Moss(t, L, 26, new Col(78, 84, 56), 10, 0.69f);
        return t;
    }
    public static Tex Coppi() {
        var t = new Tex();
        const int columns = 8, rows = 4;
        float W = (float)N / columns, len = (float)N / rows;
        var palette = new[] { new Col(196, 102, 58), new Col(172, 84, 48), new Col(212, 122, 68), new Col(154, 76, 50), new Col(202, 138, 88), new Col(182, 92, 52) };
        var ink = new Col(62, 26, 18);
        var r = new Random(31);
        var offset = new float[columns];
        for (int c = 0; c < columns; c++) offset[c] = (float)(c % 2 == 0 ? 0.0 : 0.5) * len + (float)(r.NextDouble() - 0.5) * len * 0.22f;
        Brush(t, 32, 4200, 30, 130, 8, 24, 1.57f, 0.12f, 0.11f);
        Parallel.For(0, N, y => {
            for (int x = 0; x < N; x++) {
                float u = (float)x / N, v = (float)y / N;
                float xx = x + (Fbm(u, v, 20, 3, 33) - 0.5f) * 10;
                int col = Mod((int)Math.Floor(xx / W), columns);
                float fx = xx / W - (float)Math.Floor(xx / W);
                float yy = y + offset[col] + (Fbm(u, v, 16, 3, 34) - 0.5f) * 10;
                int row = Mod((int)Math.Floor(yy / len), rows);
                float fy = yy / len - (float)Math.Floor(yy / len);
                float half = 0.355f + 0.045f * fy;               // il coppo si allarga verso la gronda
                float s = (fx - 0.5f) / half;
                int i = y * N + x;
                int pick = (int)(Hash(col, row, 35) * palette.Length) % palette.Length;
                if (Math.Abs(s) <= 1) {
                    float z = (float)Math.Sqrt(Math.Max(0, 1 - s * s));
                    float k = 0.55f + 0.55f * z - 0.14f * s;
                    k *= 0.90f + 0.22f * Hash(col, row, 36);
                    if (s > -0.62f && s < -0.30f) k *= 1.16f;            // il filo di luce sul dorso
                    if (fy > 0.905f) k *= 1.22f;                          // il labbro in fondo
                    if (fy < 0.115f) k *= 0.48f + fy * 3.2f;              // l'ombra del coppo di sopra
                    Set(t, i, palette[pick], k * t.M[i]);
                    t.H[i] = 0.45f + 0.45f * z + 0.10f * fy;
                    float line = (1 - Math.Abs(s)) * half * W;
                    float end = (1 - fy) * len;
                    if (line < 5.0f || end < 8.0f) { Set(t, i, ink, 1); t.H[i] -= 0.12f; }
                } else {
                    // il canale: piu in basso, in ombra, concavo
                    float c = (fx < 0.5f ? fx + 1 - 0.5f - half : fx - 0.5f - half) / (1 - 2 * half);
                    float z = (float)Math.Abs(c * 2 - 1);
                    float k = 0.34f + 0.30f * z;
                    if (fy > 0.93f) k *= 0.65f;
                    int other = (int)(Hash(col + (fx < 0.5f ? 0 : 1), row, 37) * palette.Length) % palette.Length;
                    Set(t, i, palette[other], k * t.M[i]);
                    t.H[i] = 0.10f + 0.20f * z;
                }
                // licheni e muschio a chiazze
                float a = Smooth(0.66f, 0.72f, Fbm(u, v, 7, 5, 38));
                if (a > 0) Mix(t, i, new Col(170, 158, 104), a * 0.55f);
                float m = Smooth(0.70f, 0.75f, Fbm(u, v, 11, 4, 39)) * (Math.Abs(s) > 0.75f ? 1 : 0.35f);
                if (m > 0) Mix(t, i, new Col(96, 108, 56), m * 0.8f);
                t.Rough[i] = 0.75f;
            }
        });
        return t;
    }
    // Celle irregolari che si ripetono: distanza dal centro piu vicino e dal secondo.
    static void Cells(float u, float v, int n, int seed, out float d1, out float d2, out int id, out float cx, out float cy) {
        float x = u * n, y = v * n;
        int xi = (int)Math.Floor(x), yi = (int)Math.Floor(y);
        d1 = 9; d2 = 9; id = 0; cx = 0; cy = 0;
        for (int j = -1; j <= 1; j++)
            for (int i = -1; i <= 1; i++) {
                int a = Mod(xi + i, n), b = Mod(yi + j, n);
                float px = xi + i + 0.15f + 0.7f * Hash(a, b, seed), py = yi + j + 0.15f + 0.7f * Hash(a, b, seed + 1);
                float dx = x - px, dy = y - py, d = (float)Math.Sqrt(dx * dx + dy * dy);
                if (d < d1) { d2 = d1; d1 = d; id = b * n + a; cx = dx; cy = dy; }
                else if (d < d2) d2 = d;
            }
    }
    public static Tex Roccia() {
        var t = new Tex();
        Brush(t, 41, 5200, 50, 220, 12, 40, -1.1f, 0.5f, 0.12f);
        var light = new Col(180, 166, 144);
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float wu = u + (Fbm(u, v, 8, 4, 42) - 0.5f) * 0.09f, wv = v + (Fbm(u, v, 8, 4, 43) - 0.5f) * 0.09f;
            float d1, d2, cx, cy; int id;
            Cells(wu, wv, 5, 44, out d1, out d2, out id, out cx, out cy);
            float edge = (d2 - d1) * N / 5;                      // distanza dalla frattura, in punti
            float tone = 0.78f + 0.42f * Hash(id, 3, 45);
            float slope = 1 + (-cy) * (0.20f + 0.25f * Hash(id, 4, 46)) + (-cx) * 0.14f;
            Set(t, i, new Col(132, 122, 108), tone * slope * t.M[i]);
            if (edge < 46 && cy < 0) Mix(t, i, light, Smooth(46, 8, edge) * 0.55f);
            if (edge < 10) Set(t, i, new Col(62, 52, 46), 1);
            float m = Smooth(0.62f, 0.70f, Fbm(u, v, 6, 5, 47));
            if (m > 0) Mix(t, i, new Col(108, 118, 60), m * 0.65f);
            t.H[i] = edge < 10 ? 0.1f : 0.35f + 0.5f * Smooth(8, 70, edge) * Sat(tone * slope - 0.3f);
        });
        return t;
    }
    public static Tex Terra() {
        var t = new Tex();
        Brush(t, 51, 6500, 30, 150, 10, 40, 0.2f, 1.6f, 0.14f);
        Speckle(t, 52, 9000, 3, 12, 0.30f);
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float n = Fbm(u, v, 6, 4, 53);
            Set(t, i, new Col(146, 114, 82), (0.82f + 0.36f * n) * t.M[i]);
            t.H[i] = 0.3f + 0.25f * n;
            t.Rough[i] = 0.95f;
        });
        // sassolini con il contorno, la luce sopra e l'ombra sotto
        var r = new Random(54);
        for (int k = 0; k < 520; k++) {
            float x = (float)r.NextDouble() * N, y = (float)r.NextDouble() * N, s = 14 + (float)(r.NextDouble() * r.NextDouble()) * 52;
            float a = (float)r.NextDouble() * 3.14f, tone = 0.85f + (float)r.NextDouble() * 0.35f;
            var col = r.NextDouble() < 0.5 ? new Col(150, 140, 126) : new Col(172, 140, 108);
            Stroke(x, y + s * 0.18f, s * 1.5f, s, a, (i, c, side) => { Mix(t, i, new Col(72, 52, 38), c * 0.8f); });
            Stroke(x, y, s * 1.45f, s * 0.92f, a, (i, c, side) => {
                Set(t, i, col, tone * (1 - 0.18f * side));
                t.H[i] = 0.55f + 0.3f * (1 - side * side);
            });
        }
        return t;
    }
    public static Tex Prato() {
        var t = new Tex();
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float n = Fbm(u, v, 5, 4, 61);
            Set(t, i, new Col(112, 128, 66), 0.82f + 0.36f * n);
            t.H[i] = 0.25f;
            t.Rough[i] = 0.95f;
        });
        var r = new Random(62);
        var greens = new[] { new Col(128, 148, 70), new Col(98, 118, 56), new Col(152, 164, 84), new Col(84, 104, 52), new Col(138, 156, 72) };
        for (int k = 0; k < 2900; k++) {                        // ciuffi a ventaglio
            float x = (float)r.NextDouble() * N, y = (float)r.NextDouble() * N;
            var col = greens[r.Next(greens.Length)];
            float big = 0.7f + (float)r.NextDouble() * 0.8f;
            int blades = 3 + r.Next(4);
            for (int b = 0; b < blades; b++) {
                float a = -1.57f + (b - (blades - 1) * 0.5f) * 0.42f + (float)(r.NextDouble() - 0.5) * 0.3f;
                float l = (34 + (float)r.NextDouble() * 30) * big;
                float mx = x + (float)Math.Cos(a) * l * 0.5f, my = y + (float)Math.Sin(a) * l * 0.5f;
                Stroke(mx + 3, my + 4, l, 9 * big, a, (i, c, s) => { Mix(t, i, new Col(52, 70, 36), c * 0.55f); });
                Stroke(mx, my, l, 9 * big, a, (i, c, s) => {
                    Mix(t, i, col, c);
                    if (s < -0.1f) Mix(t, i, new Col(190, 200, 110), c * 0.28f);
                    t.H[i] = Math.Max(t.H[i], 0.3f + 0.35f * c);
                });
            }
        }
        return t;
    }
    public static Tex Corteccia() {
        var t = new Tex();
        Brush(t, 71, 4200, 60, 260, 6, 20, 1.57f, 0.12f, 0.16f);
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float x = u * 11 + (Value(u, v, 6, 5, 72) - 0.5f) * 0.8f + (Value(u, v, 18, 22, 73) - 0.5f) * 0.3f;
            float f = x - (float)Math.Floor(x);
            float ridge = 1 - Math.Abs(f * 2 - 1);
            float cut = Value(u, v, 22, 8, 74);
            float z = Smooth(0.10f, 0.55f, ridge) * (cut > 0.30f ? 1 : 0.35f);
            float k = 0.62f + 0.55f * z + (f < 0.5f ? 0.10f : -0.08f);
            Set(t, i, new Col(118, 90, 66), k * t.M[i]);
            if (ridge < 0.12f) Set(t, i, new Col(52, 36, 26), 1);
            float m = Smooth(0.66f, 0.74f, Fbm(u, v, 5, 5, 75));
            if (m > 0) Mix(t, i, new Col(112, 120, 72), m * 0.6f);
            t.H[i] = 0.2f + 0.65f * z;
        });
        return t;
    }
    public static Tex Metallo() {
        var t = new Tex();
        Brush(t, 81, 3200, 160, 560, 10, 34, 1.57f, 0.05f, 0.055f);
        Brush(t, 82, 500, 200, 520, 90, 200, 0.8f, 0.5f, 0.06f);
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float n = Fbm(u, v, 4, 5, 83);
            Set(t, i, new Col(150, 150, 150), (0.86f + 0.28f * n) * t.M[i]);
            t.H[i] = 0.5f + (n - 0.5f) * 0.2f;
            t.Rough[i] = 0.55f + 0.3f * n;
        });
        var r = new Random(84);
        for (int k = 0; k < 70; k++) {
            float x = (float)r.NextDouble() * N, y = (float)r.NextDouble() * N, a = 1.0f + (float)r.NextDouble() * 1.2f, l = 30 + (float)r.NextDouble() * 150;
            Line(t, x, y, x + (float)Math.Cos(a) * l, y + (float)Math.Sin(a) * l, 3.5f, new Col(232, 232, 232), 0.7f, 0.05f);
        }
        return t;
    }
    public static Tex Acciaio() {
        var t = new Tex();
        Brush(t, 91, 1400, 260, 700, 90, 240, -0.9f, 0.35f, 0.045f);
        Brush(t, 92, 1500, 90, 300, 8, 22, -0.9f, 0.10f, 0.07f);
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float d1, d2, cx, cy; int id;
            Cells(u + (Fbm(u, v, 10, 3, 93) - 0.5f) * 0.05f, v + (Fbm(u, v, 10, 3, 94) - 0.5f) * 0.05f, 11, 95, out d1, out d2, out id, out cx, out cy);
            float dent = 1 + (-cy - cx * 0.5f) * 0.11f + (Hash(id, 1, 96) - 0.5f) * 0.05f;
            float patina = Smooth(0.60f, 0.72f, Fbm(u, v, 5, 5, 97));
            Set(t, i, new Col(160, 160, 164), dent * t.M[i]);
            Mix(t, i, new Col(100, 82, 68), patina * 0.55f);
            t.H[i] = 0.5f + 0.25f * Sat(d1);
            t.Rough[i] = 0.5f + 0.4f * patina;
        });
        var r = new Random(98);
        for (int k = 0; k < 200; k++) {
            float x = (float)r.NextDouble() * N, y = (float)r.NextDouble() * N, a = (float)r.NextDouble() * 6.28f, l = 26 + (float)(r.NextDouble() * r.NextDouble()) * 220;
            float x1 = x + (float)Math.Cos(a) * l, y1 = y + (float)Math.Sin(a) * l;
            Line(t, x, y + 4, x1, y1 + 4, 4.5f, new Col(52, 48, 46), 0.55f, 0.04f);
            Line(t, x, y, x1, y1, 3.5f, new Col(240, 240, 236), 0.8f, 0);
        }
        return t;
    }
    static Tex Weave(int seed, int thread, float contrast, float mottle, Col col) {
        var t = new Tex();
        Brush(t, seed, 2200, 50, 220, 14, 50, 0.3f, 1.6f, mottle);
        Parallel.For(0, N * N, i => {
            int x = i % N, y = i / N;
            float u = (float)x / N, v = (float)y / N;
            float wx = x + (Fbm(u, v, 30, 3, seed + 1) - 0.5f) * thread * 1.3f, wy = y + (Fbm(u, v, 30, 3, seed + 2) - 0.5f) * thread * 1.3f;
            int cx = (int)Math.Floor(wx / thread), cy = (int)Math.Floor(wy / thread);
            bool warp = Mod(cx + cy, 2) == 0;
            float f = warp ? wx / thread - cx : wy / thread - cy;
            float round = 1 - Math.Abs(f * 2 - 1);
            float own = Hash(warp ? Mod(cx, N / thread) : Mod(cy, N / thread), warp ? 0 : 1, seed + 3) - 0.5f;
            float k = 1 + contrast * (round - 0.55f) + contrast * 0.9f * own;
            Set(t, i, col, k * t.M[i]);
            t.H[i] = 0.3f + 0.4f * round;
            t.Rough[i] = 0.92f;
        });
        return t;
    }
    public static Tex Lana() {
        var t = Weave(101, 32, 0.24f, 0.07f, new Col(150, 150, 150));
        var r = new Random(105);
        for (int k = 0; k < 5200; k++) {                         // peluria
            float x = (float)r.NextDouble() * N, y = (float)r.NextDouble() * N, a = (float)r.NextDouble() * 6.28f, d = (float)(r.NextDouble() - 0.42);
            Stroke(x, y, 24, 3.5f, a, (i, c, s) => { float f = 1 + d * 0.55f * c; t.R[i] *= f; t.G[i] *= f; t.B[i] *= f; });
        }
        return t;
    }
    public static Tex Stoffa() { return Weave(111, 16, 0.17f, 0.06f, new Col(160, 160, 160)); }
    public static Tex Cuoio() {
        var t = new Tex();
        Brush(t, 121, 1200, 120, 420, 50, 150, 0.7f, 1.6f, 0.07f);
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float d1, d2, cx, cy; int id;
            Cells(u + (Fbm(u, v, 40, 2, 122) - 0.5f) * 0.02f, v + (Fbm(u, v, 40, 2, 123) - 0.5f) * 0.02f, 46, 124, out d1, out d2, out id, out cx, out cy);
            float edge = d2 - d1;
            float k = 0.95f + 0.16f * Smooth(0.0f, 0.35f, edge) - 0.10f * cy + (Hash(id, 2, 125) - 0.5f) * 0.12f;
            float wear = Smooth(0.58f, 0.80f, Fbm(u, v, 5, 5, 126)) * 0.55f;
            Set(t, i, new Col(132, 120, 108), k * t.M[i] * (1 + 0.38f * wear));
            t.H[i] = 0.3f + 0.4f * Smooth(0.0f, 0.35f, edge);
            t.Rough[i] = 0.62f + 0.2f * (1 - wear);
        });
        var r = new Random(127);
        for (int k = 0; k < 90; k++)
            Crack(t, r, (float)r.NextDouble() * N, (float)r.NextDouble() * N, (float)r.NextDouble() * 6.28f, 5, 26, 6, new Col(66, 52, 44), new Col(196, 182, 164));
        return t;
    }
    public static Tex Asfalto() {
        var t = new Tex();
        Brush(t, 131, 2600, 60, 260, 16, 60, 0.2f, 1.6f, 0.09f);
        Speckle(t, 132, 26000, 3, 10, 0.55f);
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float n = Fbm(u, v, 7, 4, 133);
            Set(t, i, new Col(100, 100, 106), (0.86f + 0.28f * n) * t.M[i]);
            t.H[i] = 0.4f + 0.2f * n;
        });
        var r = new Random(134);
        for (int k = 0; k < 7; k++)
            Crack(t, r, (float)r.NextDouble() * N, (float)r.NextDouble() * N, (float)r.NextDouble() * 6.28f, 14, 44, 7, new Col(40, 40, 44), new Col(140, 140, 146));
        return t;
    }

    // ---------------------------------------------------------------- dal pacchetto
    static byte[] Pixels(string path) {
        using (var src = new Bitmap(path))
        using (var bmp = new Bitmap(N, N, PixelFormat.Format32bppArgb)) {
            using (var g = Graphics.FromImage(bmp)) {
                g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.HighQuality;
                g.DrawImage(src, 0, 0, N, N);
            }
            var d = bmp.LockBits(new Rectangle(0, 0, N, N), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            var px = new byte[N * N * 4];
            Marshal.Copy(d.Scan0, px, 0, px.Length);
            bmp.UnlockBits(d);
            return px;
        }
    }
    // Sposta il colore; la luminosita la rimette a posto Save.
    public static void Tint(Tex t, float r, float g, float b) {
        for (int i = 0; i < t.R.Length; i++) { t.R[i] = Sat(t.R[i] * r); t.G[i] = Sat(t.G[i] * g); t.B[i] = Sat(t.B[i] * b); }
    }

    // 'contrast' allarga o stringe le differenze di chiaro; 'saturate' quelle di colore.
    public static Tex Pack(string stem, float contrast, float saturate) {
        var t = new Tex();
        var a = Pixels(stem + "_albedo.png");
        var n = Pixels(stem + "_normal.png");
        var rough = Pixels(stem + "_roughness.png");
        t.Nx = new float[N * N]; t.Ny = new float[N * N];
        var lum = new float[N * N];
        double mean = 0;
        for (int i = 0; i < N * N; i++) { lum[i] = (0.11f * a[i * 4] + 0.59f * a[i * 4 + 1] + 0.30f * a[i * 4 + 2]) / 255f; mean += lum[i]; }
        float middle = (float)(mean / (N * N));
        Parallel.For(0, N * N, i => {
            float l = lum[i];
            float target = Math.Max(0.02f, middle + (l - middle) * contrast);
            float k = target / Math.Max(l, 0.02f);
            float r = a[i * 4 + 2] / 255f, g = a[i * 4 + 1] / 255f, b = a[i * 4] / 255f;
            t.R[i] = Sat((l + (r - l) * saturate) * k);
            t.G[i] = Sat((l + (g - l) * saturate) * k);
            t.B[i] = Sat((l + (b - l) * saturate) * k);
            // Le mappe del pacchetto sono OpenGL: il verde va capovolto.
            t.Nx[i] = n[i * 4 + 2] / 255f * 2 - 1;
            t.Ny[i] = -(n[i * 4 + 1] / 255f * 2 - 1);
            t.Rough[i] = rough[i * 4 + 2] / 255f;
        });
        var smooth = Blur(lum, 3);
        var sorted = new float[N * N / 61];
        for (int i = 0; i < sorted.Length; i++) sorted[i] = smooth[i * 61];
        Array.Sort(sorted);
        float lo = sorted[sorted.Length / 12], hi = sorted[sorted.Length * 9 / 10];
        for (int i = 0; i < N * N; i++) t.H[i] = 0.1f + 0.8f * Sat((smooth[i] - lo) / Math.Max(hi - lo, 0.01f));
        return t;
    }
    // Media mobile quadrata che si ripete ai bordi.
    static float[] Blur(float[] src, int radius) {
        var tmp = new float[N * N];
        var dst = new float[N * N];
        float k = 1f / (radius * 2 + 1);
        Parallel.For(0, N, y => {
            float s = 0;
            for (int x = -radius; x <= radius; x++) s += src[y * N + Mod(x, N)];
            for (int x = 0; x < N; x++) {
                tmp[y * N + x] = s * k;
                s += src[y * N + Mod(x + radius + 1, N)] - src[y * N + Mod(x - radius, N)];
            }
        });
        Parallel.For(0, N, x => {
            float s = 0;
            for (int y = -radius; y <= radius; y++) s += tmp[Mod(y, N) * N + x];
            for (int y = 0; y < N; y++) {
                dst[y * N + x] = s * k;
                s += tmp[Mod(y + radius + 1, N) * N + x] - tmp[Mod(y - radius, N) * N + x];
            }
        });
        return dst;
    }

    // ---------------------------------------------------------------- salvataggio
    static double ToLinear(double c) { return c <= 0.04045 ? c / 12.92 : Math.Pow((c + 0.055) / 1.055, 2.4); }
    static double ToSrgb(double c) { return c <= 0.0031308 ? c * 12.92 : 1.055 * Math.Pow(c, 1 / 2.4) - 0.055; }
    static double Mean(Tex t, double k) {
        double s = 0; int n = 0;
        for (int i = 0; i < N * N; i += 17, n++)
            s += 0.2126 * ToLinear(Math.Min(1, Math.Max(0, t.R[i]))) * k + 0.7152 * ToLinear(Math.Min(1, Math.Max(0, t.G[i]))) * k + 0.0722 * ToLinear(Math.Min(1, Math.Max(0, t.B[i]))) * k;
        return s / n;
    }
    // Luminosita media (lineare) di una foto: le tinte dei palazzi sono tarate su quella.
    public static double PhotoMean(string path) {
        var px = Pixels(path);
        double s = 0; int n = 0;
        for (int i = 0; i < N * N; i += 17, n++)
            s += 0.2126 * ToLinear(px[i * 4 + 2] / 255.0) + 0.7152 * ToLinear(px[i * 4 + 1] / 255.0) + 0.0722 * ToLinear(px[i * 4] / 255.0);
        return s / n;
    }
    static void SaveJpg(string path, byte[] px) {
        using (var bmp = new Bitmap(N, N, PixelFormat.Format32bppArgb)) {
            var d = bmp.LockBits(new Rectangle(0, 0, N, N), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
            Marshal.Copy(px, 0, d.Scan0, px.Length);
            bmp.UnlockBits(d);
            ImageCodecInfo jpg = null;
            foreach (var c in ImageCodecInfo.GetImageEncoders()) if (c.MimeType == "image/jpeg") jpg = c;
            var p = new EncoderParameters(1);
            p.Param[0] = new EncoderParameter(System.Drawing.Imaging.Encoder.Quality, 90L);
            bmp.Save(path, jpg, p);
        }
    }
    static byte Byte(float x) { return (byte)(Sat(x) * 255 + 0.5f); }
    public static void Save(Tex t, string dir, double target, float relief, float cavity) {
        System.IO.Directory.CreateDirectory(dir);
        double gain = 1;
        if (target > 0) {
            double m = Mean(t, 1);
            gain = target / Math.Max(m, 1e-4);
        }
        var diff = new byte[N * N * 4];
        Parallel.For(0, N * N, i => {
            double r = ToLinear(Sat(t.R[i])) * gain, g = ToLinear(Sat(t.G[i])) * gain, b = ToLinear(Sat(t.B[i])) * gain;
            diff[i * 4] = Byte((float)ToSrgb(Math.Min(1, b)));
            diff[i * 4 + 1] = Byte((float)ToSrgb(Math.Min(1, g)));
            diff[i * 4 + 2] = Byte((float)ToSrgb(Math.Min(1, r)));
            diff[i * 4 + 3] = 255;
        });
        SaveJpg(System.IO.Path.Combine(dir, "diff.jpg"), diff);
        var blurred = Blur(t.H, 18);
        var height = new byte[N * N * 4];
        var normal = new byte[N * N * 4];
        var arm = new byte[N * N * 4];
        Parallel.For(0, N * N, i => {
            int x = i % N, y = i / N;
            float nx, ny;
            if (t.Nx != null) { nx = t.Nx[i]; ny = t.Ny[i]; }
            else {
                float gx = t.H[y * N + Mod(x + 2, N)] - t.H[y * N + Mod(x - 2, N)];
                float gy = t.H[Mod(y + 2, N) * N + x] - t.H[Mod(y - 2, N) * N + x];
                nx = -gx * relief; ny = -gy * relief;
                float len = (float)Math.Sqrt(nx * nx + ny * ny + 1);
                nx /= len; ny /= len;
            }
            float nz = (float)Math.Sqrt(Math.Max(0, 1 - nx * nx - ny * ny));
            normal[i * 4] = Byte(nz * 0.5f + 0.5f); normal[i * 4 + 1] = Byte(ny * 0.5f + 0.5f); normal[i * 4 + 2] = Byte(nx * 0.5f + 0.5f); normal[i * 4 + 3] = 255;
            byte h = Byte(t.H[i]);
            height[i * 4] = h; height[i * 4 + 1] = h; height[i * 4 + 2] = h; height[i * 4 + 3] = 255;
            float ao = Math.Max(0.35f, 1 - Math.Max(0, blurred[i] - t.H[i]) * cavity);
            arm[i * 4] = 0; arm[i * 4 + 1] = Byte(t.Rough[i]); arm[i * 4 + 2] = Byte(ao); arm[i * 4 + 3] = 255;
        });
        SaveJpg(System.IO.Path.Combine(dir, "height.jpg"), height);
        SaveJpg(System.IO.Path.Combine(dir, "normal.jpg"), normal);
        SaveJpg(System.IO.Path.Combine(dir, "arm.jpg"), arm);
    }
}
'@

# ---------------------------------------------------------------- il pacchetto
$release = 'https://github.com/tenlyra-ai/aiboom-anime-cel-textures-2k-cc0/releases/download/v1.0.0'
$groups = @{
    '02' = @{ file = 'aiboom-anime-cel-2k-02_Shrine_Stone_Cobble-v1.0.0.zip'; sha = '37620c9cc6803693e90436ad1e5a59f7444d58d2858eca34c40df7ef67fc3c47' }
    '03' = @{ file = 'aiboom-anime-cel-2k-03_Tatami_Temple_Wood-v1.0.0.zip'; sha = '061e06ce0643be5da3037b11e57379d162f83f90c971f794229ce4532148e5ec' }
    '05' = @{ file = 'aiboom-anime-cel-2k-05_Roof_Tiles_Plaster-v1.0.0.zip'; sha = 'c77134a8a76ab387fc1ba82008abbc2c7a678021aff832a4762f8793a65997a5' }
    '08' = @{ file = 'aiboom-anime-cel-2k-08_Town_Market_Runes-v1.0.0.zip'; sha = '800a468b4f2b63b35d8c0c93628a7cb7630f2e6f147b3252d65169bb16a11bdf' }
}
function Get-PackStem([string]$group, [string]$name) {
    $info = $groups[$group]
    $dir = Join-Path $Cache "g$group"
    New-Item -ItemType Directory -Force $dir | Out-Null
    $zip = Join-Path $dir 'gruppo.zip'
    if (-not (Test-Path $zip) -or (Get-FileHash $zip -Algorithm SHA256).Hash -ne $info.sha) {
        Write-Host "scarico $($info.file)..."
        Invoke-WebRequest "$release/$($info.file)" -UserAgent 'asset-fetch/1.0' -OutFile $zip -TimeoutSec 1800 -UseBasicParsing
        if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $info.sha) { throw "SHA256 errato: $($info.file)" }
    }
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($map in 'albedo', 'normal', 'roughness') {
            $wanted = "${name}_$map.png"   # solo i nomi attesi, in una cartella decisa qui
            $entry = $archive.Entries | Where-Object Name -eq $wanted | Select-Object -First 1
            if (-not $entry) { throw "manca $wanted nel pacchetto" }
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, (Join-Path $dir $wanted), $true)
        }
    } finally { $archive.Dispose() }
    return (Join-Path $dir $name)
}

# ---------------------------------------------------------------- cosa fare
# photo = di quale foto prendere la luminosita (nessuna: la tinta la decide il gioco); relief/cavity = rilievo e fughe
$list = [ordered]@{
    terra     = @{ make = { [Paint]::Terra() };     photo = 'soil';    gain = 1.0; relief = 3.0; cavity = 1.0 }
    acciaio   = @{ make = { [Paint]::Acciaio() };   photo = '';        gain = 1.0; relief = 1.4; cavity = 0.4 }
    roccia    = @{ make = { [Paint]::Roccia() };    photo = 'rock';    gain = 1.0; relief = 4.5; cavity = 1.2 }
    lana      = @{ make = { [Paint]::Lana() };      photo = '';        gain = 1.0; relief = 1.5; cavity = 0.4 }
    lastroni  = @{ make = { [Paint]::Lastroni() };  photo = 'abbeyf';  gain = 1.05; relief = 3.5; cavity = 1.2 }
    mattoni   = @{ pack = '08'; name = 'warm_bakery_cottage_brick'; contrast = 1.05; saturate = 0.86; target = 0.17; cavity = 0.9 }
    ciottoli  = @{ pack = '02'; name = 'village_cobblestone_lane';  contrast = 1.1; saturate = 0.80; photo = 'courtf'; gain = 1.0; cavity = 1.1 }
    conci     = @{ pack = '02'; name = 'ancient_temple_stone_blocks'; contrast = 1.25; saturate = 0.85; photo = 'ruin'; gain = 1.12; cavity = 1.1; tint = @(1.14, 1.0, 0.77) }
    corteccia = @{ make = { [Paint]::Corteccia() }; photo = 'bark';    gain = 1.0; relief = 3.5; cavity = 1.1 }
    assi      = @{ pack = '03'; name = 'aged_cedar_shrine_boarding'; contrast = 1.25; saturate = 0.95; photo = 'wood'; gain = 1.0; cavity = 0.9 }
    metallo   = @{ make = { [Paint]::Metallo() };   photo = '';        gain = 1.0; relief = 1.2; cavity = 0.3 }
    stoffa    = @{ make = { [Paint]::Stoffa() };    photo = '';        gain = 1.0; relief = 1.0; cavity = 0.3 }
    cuoio     = @{ make = { [Paint]::Cuoio() };     photo = '';        gain = 1.0; relief = 1.6; cavity = 0.5 }
    prato     = @{ make = { [Paint]::Prato() };     photo = 'soil';    gain = 1.35; relief = 2.0; cavity = 0.8 }
    intonaco  = @{ pack = '05'; name = 'aged_ochre_cottage_stucco'; contrast = 1.7; saturate = 1.0; photo = ''; gain = 1.0; cavity = 0.3 }
    coppi     = @{ make = { [Paint]::Coppi() };     photo = 'roof';    gain = 1.1; relief = 4.0; cavity = 1.2 }
    marmo     = @{ make = { [Paint]::Marmo() };     photo = '';        gain = 1.0; relief = 2.0; cavity = 0.6 }
    selciato  = @{ make = { [Paint]::Selciato() };  photo = 'street';  gain = 1.05; relief = 3.5; cavity = 1.2 }
    asfalto   = @{ make = { [Paint]::Asfalto() };   photo = 'asphalt'; gain = 1.0; relief = 2.0; cavity = 0.6 }
}
foreach ($key in $list.Keys) {
    if ($only.Count -and $only -notcontains $key) { continue }
    $item = $list[$key]
    $clock = [Diagnostics.Stopwatch]::StartNew()
    if ($item.pack) { $tex = [Paint]::Pack((Get-PackStem $item.pack $item.name), $item.contrast, $item.saturate); $relief = 0 }
    else { $tex = & $item.make; $relief = $item.relief }
    if ($item.tint) { [Paint]::Tint($tex, $item.tint[0], $item.tint[1], $item.tint[2]) }
    $target = [double]$item.target
    if ($item.photo) { $target = [Paint]::PhotoMean((Join-Path $photos "$($item.photo)\diff.jpg")) * $item.gain }
    [Paint]::Save($tex, (Join-Path $out $key), $target, $relief, $item.cavity)
    Write-Host ("{0,-10} {1,6:N1} s" -f $key, $clock.Elapsed.TotalSeconds)
}
Write-Host 'Fatto.'
