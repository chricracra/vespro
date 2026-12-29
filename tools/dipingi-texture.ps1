# Disegna le texture dipinte dello stile a cartone (assets\textures_dipinte). I risultati stanno nella repository:
# lo script serve solo a rifarle. Sono tutte disegnate da zero qui sotto, senza immagini di partenza: dalle foto
# di assets\textures prende soltanto la luminosita media, su cui sono tarate le tinte dei palazzi.
#   -Solo a,b   rifa solo le texture indicate
param([string]$Solo)
$only = @($Solo -split ',' | Where-Object { $_ })
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$photos = Join-Path $root 'assets\textures'
$out = Join-Path $root 'assets\textures_dipinte'
Add-Type -AssemblyName System.Drawing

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
        Speckle(t, 52, 1800, 8, 22, 0.26f);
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
        Brush(t, 91, 130, 900, 1900, 90, 240, -0.9f, 0.07f, 0.20f);
        Parallel.For(0, N * N, i => {
            Set(t, i, new Col(160, 160, 165), Flat(t.M[i], 0.07f));
            t.H[i] = 0.5f;
            t.Rough[i] = 0.48f;
        });
        var r = new Random(98);
        for (int k = 0; k < 16; k++) {
            float x = (float)r.NextDouble() * N, y = (float)r.NextDouble() * N, a = -0.9f + (float)(r.NextDouble() - 0.5) * 1.6f, l = 60 + (float)r.NextDouble() * 180;
            float x1 = x + (float)Math.Cos(a) * l, y1 = y + (float)Math.Sin(a) * l;
            Line(t, x, y + 6, x1, y1 + 6, 6, new Col(74, 70, 84), 0.6f, 0);
            Line(t, x, y, x1, y1, 5, new Col(232, 234, 240), 0.85f, 0);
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
        var t = Weave(101, 32, 0.09f, 0.10f, new Col(150, 150, 150));
        var r = new Random(105);
        for (int k = 0; k < 900; k++) {                          // peluria
            float x = (float)r.NextDouble() * N, y = (float)r.NextDouble() * N, a = (float)r.NextDouble() * 6.28f, d = (float)(r.NextDouble() - 0.42);
            Stroke(x, y, 24, 3.5f, a, (i, c, s) => { float f = 1 + d * 0.55f * c; t.R[i] *= f; t.G[i] *= f; t.B[i] *= f; });
        }
        return t;
    }
    public static Tex Stoffa() { return Weave(111, 16, 0.06f, 0.09f, new Col(160, 160, 160)); }
    public static Tex Cuoio() {
        var t = new Tex();
        Brush(t, 121, 1200, 120, 420, 50, 150, 0.7f, 1.6f, 0.07f);
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float d1, d2, cx, cy; int id;
            Cells(u + (Fbm(u, v, 40, 2, 122) - 0.5f) * 0.02f, v + (Fbm(u, v, 40, 2, 123) - 0.5f) * 0.02f, 46, 124, out d1, out d2, out id, out cx, out cy);
            float edge = d2 - d1;
            float k = 0.98f + 0.07f * Smooth(0.0f, 0.35f, edge) - 0.04f * cy + (Hash(id, 2, 125) - 0.5f) * 0.05f;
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
        Brush(t, 131, 700, 180, 620, 60, 170, 0.2f, 1.6f, 0.15f);
        Speckle(t, 132, 500, 10, 22, 0.34f);
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float n = Fbm(u, v, 7, 4, 133);
            Set(t, i, new Col(102, 100, 110), (0.96f + 0.08f * n) * Flat(t.M[i], 0.075f));
            t.H[i] = 0.4f + 0.2f * n;
        });
        var r = new Random(134);
        for (int k = 0; k < 9; k++)
            Crack(t, r, (float)r.NextDouble() * N, (float)r.NextDouble() * N, (float)r.NextDouble() * 6.28f, 14, 44, 9, new Col(36, 34, 46), new Col(154, 150, 160));
        return t;
    }

    // ---------------------------------------------------------------- la pittura a campiture dello stile a cartone
    // Le pennellate di M ridotte a tre toni netti: chiaro, medio, scuro.
    static float Flat(float m, float step) { return 1 + step * (Smooth(1.025f, 1.040f, m) - Smooth(0.975f, 0.960f, m)); }
    static readonly Col Glow = new Col(255, 232, 184), Dusk = new Col(58, 36, 84);
    // Pietre in corsi: tinte ben diverse, un filo di luce calda sopra e a sinistra, ombra viola sotto e a destra,
    // fughe larghe e irregolari, inchiostro attorno a ogni pietra.
    static void Painted(Tex t, Layout L, int seed, Col[] palette, Col joint, float jointW, float band, float spread, float step) {
        var r = new Random(seed);
        var baseCol = new Col[L.Count];
        var tone = new float[L.Count];
        for (int k = 0; k < L.Count; k++) { baseCol[k] = palette[r.Next(palette.Length)]; tone[k] = 1 + (float)(r.NextDouble() * 2 - 1) * spread; }
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N, d = L.Edge[i];
            float jw = jointW * (0.60f + 0.80f * Value(u, v, 40, 40, seed + 3));
            if (d < jw) { Set(t, i, joint, 0.9f + 0.2f * Value(u, v, 90, 90, seed + 4)); t.H[i] = 0.1f; t.Rough[i] = 0.95f; return; }
            Set(t, i, baseCol[L.Id[i]], tone[L.Id[i]] * Flat(t.M[i], step));
            float bw = band * (0.45f + 1.1f * Value(u, v, 26, 26, seed + 5));
            if (d < jw + bw) { if (L.Side[i] < 2) Mix(t, i, Glow, 0.34f); else Mix(t, i, Dusk, 0.38f); }
            if (d < jw + 5) Mix(t, i, joint, 0.62f);
            t.H[i] = 0.42f + 0.45f * Smooth(jw, jw + band * 1.8f, d);
            t.Rough[i] = 0.85f;
        });
    }
    // Scheggiature agli angoli: piccoli morsi del colore della fuga.
    static void Chips(Tex t, Layout L, int seed, float share, Col joint) {
        var r = new Random(seed);
        foreach (var b in L.Boxes) {
            if (r.NextDouble() > share) continue;
            float x = r.NextDouble() < 0.5 ? b[0] + 20 : b[2] - 20, y = r.NextDouble() < 0.5 ? b[1] + 20 : b[3] - 20;
            Stroke(x, y, 50 + (float)r.NextDouble() * 60, 16 + (float)r.NextDouble() * 22, (float)r.NextDouble() * 3.14f,
                   (i, c, s) => { Mix(t, i, joint, c); t.H[i] -= 0.25f * c; });
        }
    }
    public static Tex Conci() {
        var t = new Tex();
        Brush(t, 201, 1500, 80, 300, 30, 90, -0.6f, 0.35f, 0.16f);
        var L = Courses(202, 7, 0.16f, 1.15f, 2.2f, 7.0f, 30);
        var joint = new Col(70, 48, 52);
        Painted(t, L, 203, new[] { new Col(198, 162, 112), new Col(176, 140, 100), new Col(214, 184, 134), new Col(158, 128, 112), new Col(190, 142, 108) },
                joint, 14, 17, 0.07f, 0.09f);
        Chips(t, L, 204, 0.45f, joint);
        CrackStones(t, L, 205, 0.16f, joint, new Col(232, 208, 166), 6);
        Moss(t, L, 206, new Col(104, 116, 58), 14, 0.70f);
        return t;
    }
    public static Tex Mattoni() {
        var t = new Tex();
        Brush(t, 211, 2600, 50, 170, 16, 44, -0.4f, 0.3f, 0.15f);
        var L = Courses(212, 12, 0.04f, 2.0f, 2.5f, 4.0f, 18);
        var joint = new Col(198, 176, 152);
        Painted(t, L, 213, new[] { new Col(172, 96, 72), new Col(188, 116, 84), new Col(154, 84, 72), new Col(198, 136, 100), new Col(138, 78, 80), new Col(176, 108, 78) },
                joint, 8, 8, 0.08f, 0.10f);
        Chips(t, L, 214, 0.20f, joint);
        return t;
    }
    public static Tex Lastroni() {
        var t = new Tex();
        Brush(t, 11, 1600, 80, 320, 30, 100, -0.55f, 0.40f, 0.16f);
        var L = Courses(13, 4, 0.14f, 1.1f, 2.1f, 9.0f, 40);
        var joint = new Col(56, 42, 52);
        Painted(t, L, 14, new[] { new Col(178, 162, 136), new Col(148, 142, 136), new Col(194, 174, 140), new Col(160, 150, 146), new Col(136, 138, 144) },
                joint, 13, 22, 0.06f, 0.08f);
        Chips(t, L, 17, 0.55f, joint);
        CrackStones(t, L, 15, 0.30f, joint, new Col(226, 212, 186), 7);
        Moss(t, L, 16, new Col(98, 108, 58), 13, 0.68f);
        return t;
    }
    public static Tex Selciato() {
        var t = new Tex();
        Brush(t, 21, 2200, 60, 220, 22, 70, 0.6f, 0.45f, 0.16f);
        var L = Courses(23, 6, 0.18f, 0.9f, 1.8f, 13.0f, 58);
        var joint = new Col(42, 32, 46);
        Painted(t, L, 24, new[] { new Col(124, 128, 140), new Col(150, 142, 130), new Col(108, 114, 130), new Col(164, 148, 126), new Col(132, 124, 130) },
                joint, 14, 20, 0.08f, 0.10f);
        CrackStones(t, L, 25, 0.14f, joint, new Col(196, 192, 196), 6);
        Moss(t, L, 26, new Col(88, 100, 60), 14, 0.71f);
        return t;
    }
    public static Tex Ciottoli() {
        var t = new Tex();
        Brush(t, 221, 2400, 40, 150, 18, 48, -0.7f, 0.6f, 0.16f);
        var palette = new[] { new Col(130, 136, 148), new Col(160, 150, 136), new Col(180, 156, 122), new Col(142, 128, 136), new Col(110, 118, 132) };
        var joint = new Col(56, 40, 46);
        const int n = 8;
        Parallel.For(0, N * N, i => {
            float u = (float)(i % N) / N, v = (float)(i / N) / N;
            float wu = u + (Fbm(u, v, 14, 3, 222) - 0.5f) * 0.045f, wv = v + (Fbm(u, v, 14, 3, 227) - 0.5f) * 0.045f;
            float d1, d2, cx, cy; int id;
            Cells(wu, wv, n, 223, out d1, out d2, out id, out cx, out cy);
            float edge = Math.Min((d2 - d1) * 0.5f, 0.68f - d1) * N / n;
            if (edge < 10) {
                Set(t, i, joint, 0.85f + 0.3f * Value(u, v, 90, 90, 228));
                float m = Smooth(0.66f, 0.72f, Fbm(u, v, 9, 4, 229));
                if (m > 0) Mix(t, i, new Col(100, 112, 58), m);
                t.H[i] = 0.1f; t.Rough[i] = 0.95f;
                return;
            }
            Set(t, i, palette[(int)(Hash(id, 4, 225) * palette.Length) % palette.Length], (0.90f + 0.20f * Hash(id, 3, 224)) * Flat(t.M[i], 0.09f));
            float slope = cy * 0.9f + cx * 0.45f;                  // negativo in alto a sinistra: li batte la luce
            if (slope < -0.17f && edge < 40) Mix(t, i, Glow, 0.36f);
            if (slope > 0.10f && edge < 52) Mix(t, i, Dusk, 0.38f);
            if (edge < 15) Mix(t, i, joint, 0.62f);
            t.H[i] = 0.35f + 0.5f * Smooth(10, 70, edge);
            t.Rough[i] = 0.80f;
        });
        return t;
    }
    // Assi verticali: tinte diverse, fessure a inchiostro, venature lunghe disegnate, qualche nodo e i chiodi.
    public static Tex Assi() {
        var t = new Tex();
        Brush(t, 231, 1100, 260, 800, 18, 52, 1.5708f, 0.02f, 0.18f);
        const int planks = 7;
        float W = (float)N / planks;
        var palette = new[] { new Col(132, 82, 48), new Col(154, 98, 56), new Col(114, 68, 46), new Col(168, 112, 64), new Col(140, 84, 60) };
        var ink = new Col(44, 24, 28);
        Parallel.For(0, N * N, i => {
            int x = i % N, y = i / N;
            float u = (float)x / N, v = (float)y / N;
            float xx = x + (Value(u, v, 3, 5, 232) - 0.5f) * 16;
            int plank = Mod((int)Math.Floor(xx / W), planks);
            float fx = xx - (float)Math.Floor(xx / W) * W, edge = Math.Min(fx, W - fx);
            float yy = y - Hash(plank, 1, 233) * N;
            if (yy < 0) yy += N;
            float end = Math.Min(yy, N - yy);
            t.Rough[i] = 0.8f;
            if (edge < 6 || end < 5) { Set(t, i, ink, 1); t.H[i] = 0.12f; return; }
            Set(t, i, palette[(int)(Hash(plank, 2, 234) * palette.Length) % palette.Length], (0.92f + 0.16f * Hash(plank, 3, 235)) * Flat(t.M[i], 0.10f));
            float s = fx / W * 3.0f + (Value(u, v, 4, 3, 236 + plank) - 0.5f) * 1.7f, f = s - (float)Math.Floor(s);
            if (Math.Abs(f - 0.5f) < 0.045f && Value(u, v, 7, 6, 250 + plank) > 0.40f) Mix(t, i, ink, 0.42f);
            if (fx < 20) Mix(t, i, Glow, 0.24f);
            if (fx > W - 24 || end < 18) Mix(t, i, Dusk, 0.36f);
            if (edge < 10) Mix(t, i, ink, 0.6f);
            t.H[i] = 0.45f + 0.35f * Smooth(6, 30, edge);
        });
        var r = new Random(237);
        for (int p = 0; p < planks; p++) {
            float top = Hash(p, 1, 233) * N;
            for (int k = -1; k <= 1; k += 2)                        // i chiodi ai due capi
                foreach (var at in new[] { 0.28f, 0.72f }) {
                    float x = (p + at) * W, y = top + k * 46;
                    Stroke(x, y, 20, 19, 0, (i, c, s) => { Mix(t, i, ink, c); });
                    Stroke(x - 3, y - 4, 8, 6, 0.7f, (i, c, s) => { Mix(t, i, Glow, c * 0.7f); });
                }
            if (r.NextDouble() < 0.6) {                             // un nodo
                float x = (p + 0.3f + 0.4f * (float)r.NextDouble()) * W, y = (float)r.NextDouble() * N;
                Stroke(x, y, 130, 56, 1.5708f, (i, c, s) => { Mix(t, i, ink, c * 0.45f); });
                Stroke(x, y, 66, 28, 1.5708f, (i, c, s) => { Mix(t, i, ink, c * 0.85f); });
            }
        }
        return t;
    }
    // L'intonaco si ricolora con la tinta del palazzo: solo chiari e scuri, a grandi pennellate, e poche crepe.
    public static Tex Intonaco() {
        var t = new Tex();
        var fine = new Tex();
        Brush(t, 241, 800, 220, 640, 70, 180, -0.5f, 0.35f, 0.14f);
        Brush(fine, 242, 1500, 60, 230, 18, 60, -0.5f, 0.45f, 0.13f);
        Parallel.For(0, N * N, i => {
            float k = Flat(t.M[i], 0.058f) * Flat(fine.M[i], 0.030f);
            Set(t, i, new Col(188, 188, 188), k);
            t.H[i] = 0.5f + (k - 1) * 0.5f;
            t.Rough[i] = 0.9f;
        });
        var r = new Random(243);
        for (int k = 0; k < 9; k++)
            Crack(t, r, (float)r.NextDouble() * N, (float)r.NextDouble() * N, 1.57f + (float)(r.NextDouble() - 0.5) * 2.2f, 7, 34, 6,
                  new Col(96, 96, 96), new Col(232, 232, 232));
        return t;
    }

    // ---------------------------------------------------------------- lettura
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
            float gx = t.H[y * N + Mod(x + 2, N)] - t.H[y * N + Mod(x - 2, N)];
            float gy = t.H[Mod(y + 2, N) * N + x] - t.H[Mod(y - 2, N) * N + x];
            float nx = -gx * relief, ny = -gy * relief;
            float len = (float)Math.Sqrt(nx * nx + ny * ny + 1);
            nx /= len; ny /= len;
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

# ---------------------------------------------------------------- cosa fare
# photo = di quale foto prendere la luminosita (nessuna: la tinta la decide il gioco); relief/cavity = rilievo e fughe
$list = [ordered]@{
    terra     = @{ make = { [Paint]::Terra() };     photo = 'soil';    gain = 1.0; relief = 3.0; cavity = 1.0 }
    acciaio   = @{ make = { [Paint]::Acciaio() };   photo = '';        target = 0.314; relief = 1.4; cavity = 0.4 }
    roccia    = @{ make = { [Paint]::Roccia() };    photo = 'rock';    gain = 1.0; relief = 4.5; cavity = 1.2 }
    lana      = @{ make = { [Paint]::Lana() };      photo = '';        gain = 1.0; relief = 1.5; cavity = 0.4 }
    lastroni  = @{ make = { [Paint]::Lastroni() };  photo = 'abbeyf';  gain = 1.05; relief = 3.5; cavity = 1.2 }
    mattoni   = @{ make = { [Paint]::Mattoni() };   photo = '';        target = 0.17;  relief = 3.0; cavity = 0.9 }
    ciottoli  = @{ make = { [Paint]::Ciottoli() };  photo = 'courtf';  gain = 1.0; relief = 4.0; cavity = 1.1 }
    conci     = @{ make = { [Paint]::Conci() };     photo = 'ruin';    gain = 1.12; relief = 3.5; cavity = 1.1 }
    corteccia = @{ make = { [Paint]::Corteccia() }; photo = 'bark';    gain = 1.0; relief = 3.5; cavity = 1.1 }
    assi      = @{ make = { [Paint]::Assi() };      photo = 'wood';    gain = 1.0; relief = 3.0; cavity = 0.9 }
    metallo   = @{ make = { [Paint]::Metallo() };   photo = '';        gain = 1.0; relief = 1.2; cavity = 0.3 }
    stoffa    = @{ make = { [Paint]::Stoffa() };    photo = '';        gain = 1.0; relief = 1.0; cavity = 0.3 }
    cuoio     = @{ make = { [Paint]::Cuoio() };     photo = '';        gain = 1.0; relief = 1.6; cavity = 0.5 }
    prato     = @{ make = { [Paint]::Prato() };     photo = 'soil';    gain = 1.35; relief = 2.0; cavity = 0.8 }
    intonaco  = @{ make = { [Paint]::Intonaco() };  photo = '';        target = 0.505; relief = 1.2; cavity = 0.3 }
    coppi     = @{ make = { [Paint]::Coppi() };     photo = 'roof';    gain = 1.1; relief = 4.0; cavity = 1.2 }
    marmo     = @{ make = { [Paint]::Marmo() };     photo = '';        gain = 1.0; relief = 2.0; cavity = 0.6 }
    selciato  = @{ make = { [Paint]::Selciato() };  photo = 'street';  gain = 1.05; relief = 3.5; cavity = 1.2 }
    asfalto   = @{ make = { [Paint]::Asfalto() };   photo = 'asphalt'; gain = 1.0; relief = 2.0; cavity = 0.6 }
}
foreach ($key in $list.Keys) {
    if ($only.Count -and $only -notcontains $key) { continue }
    $item = $list[$key]
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $tex = & $item.make
    $target = [double]$item.target
    if ($item.photo) { $target = [Paint]::PhotoMean((Join-Path $photos "$($item.photo)\diff.jpg")) * $item.gain }
    [Paint]::Save($tex, (Join-Path $out $key), $target, $item.relief, $item.cavity)
    Write-Host ("{0,-10} {1,6:N1} s" -f $key, $clock.Elapsed.TotalSeconds)
}
Write-Host 'Fatto.'
