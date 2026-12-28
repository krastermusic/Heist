#include "gui.h"
#include "studio_fontdata.h"
#include "files.h"   // (HeistLog)
#include "hifi_assets.h"
#include "studio_material.inc"

static u32 MixRaw(u32 a, u32 b, float t) {
  t = Clamp(t, 0.f, 1.f);
  u32 out = 0;
  for (int s = 0; s < 32; s += 8) {
    float ca = (float)((a >> s) & 255), cb = (float)((b >> s) & 255);
    out |= (u32)(ca + (cb - ca) * t + 0.5f) << s;
  }
  return out;
}

// ---------------------------------------------------------------- style colour map
int gStyleOn = 0;
StyleCache gStyleLast = {0xFFFFFFFFu, 0};
StyleCache gStyleCache[1024];
static const StyleMapEntry* sTab = nullptr;
static int sTabN = 0;
static bool sExact = false;   // 9.32: a short swap list (Rhythm Machine): colours not on it are not touched
static u32 (*sFn)(u32) = nullptr;   // 10.21: a colour function instead of a table (SetStyleFn)
struct ColHash {   // 24-bit colour -> 24-bit colour, open addressing; key 0xFFFFFFFF = empty
  enum { N = 8192 };
  u32 k[N], v[N];
  int n;
  void clear() { memset(k, 0xFF, sizeof k); n = 0; }
  static u32 slot(u32 key) { return (key * 2654435761u) >> 19; }
  bool get(u32 key, u32* out) const {
    for (u32 i = slot(key);; i = (i + 1) & (N - 1)) {
      if (k[i] == 0xFFFFFFFFu) return false;
      if (k[i] == key) { *out = v[i]; return true; }
    }
  }
  void put(u32 key, u32 val) {
    if (n > N * 3 / 4) clear();
    for (u32 i = slot(key);; i = (i + 1) & (N - 1)) {
      if (k[i] == key) { v[i] = val; return; }
      if (k[i] == 0xFFFFFFFFu) { k[i] = key; v[i] = val; n++; return; }
    }
  }
};
static ColHash sMix, sNear, sRev;

static bool TabGet(u32 rgb, u32* out) {
  int lo = 0, hi = sTabN - 1;
  while (lo <= hi) {
    int m = (lo + hi) >> 1;
    if (sTab[m].from == rgb) { *out = sTab[m].to; return true; }
    if (sTab[m].from < rgb) lo = m + 1; else hi = m - 1;
  }
  return false;
}

void SetStyleMap(const StyleMapEntry* t, int n, bool exactOnly) {
  sTab = t; sTabN = t ? n : 0; gStyleOn = t ? 1 : 0;
  sExact = exactOnly;
  sFn = nullptr;
  gStyleLast.in = 0xFFFFFFFFu;
  for (StyleCache& e : gStyleCache) e.in = 0xFFFFFFFFu;
  sMix.clear(); sNear.clear(); sRev.clear();
}

void SetStyleFn(u32 (*fn)(u32)) {
  SetStyleMap(nullptr, 0);
  if (!fn) return;
  sFn = fn; sExact = true; gStyleOn = 1;   // (exact: StyleLight stays off - this is not the light HEIST skin's table)
}

u32 StyleMapSlow(u32 rgb) {
  u32 out;
  if (sFn) out = sFn(rgb) & 0xFFFFFF;   // (a mix too: the function of the mixed colour - the finish is over what is drawn)
  else if (sExact && !TabGet(rgb, &out) && !sMix.get(rgb, &out)) out = rgb;
  else if (!TabGet(rgb, &out) && !sMix.get(rgb, &out) && !sNear.get(rgb, &out)) {
    // not measured: take the nearest measured colour and keep the difference
    int best = 0; long long bd = 1LL << 40;
    int r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
    for (int i = 0; i < sTabN; i++) {
      u32 f = sTab[i].from;
      long long dr = r - (int)((f >> 16) & 255), dg = g - (int)((f >> 8) & 255), db = b - (int)(f & 255);
      long long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
      if (d < bd) { bd = d; best = i; }
    }
    u32 f = sTab[best].from, to = sTab[best].to;
    out = 0;
    for (int s = 0; s < 24; s += 8) {
      int c = (int)((to >> s) & 255) + (int)((rgb >> s) & 255) - (int)((f >> s) & 255);
      out |= (u32)Clamp(c, 0, 255) << s;
    }
    sNear.put(rgb, out);
  }
  sRev.put(out, rgb);
  return out;
}

// 9.69: a computed colour (a gradient row) that happens to be one of the swapped colours would take that colour's swap - a
// stripe. Such a colour is nudged off the table and given the swap of a neighbour instead.
// 9.69: a colour of its own in the other styles (dark: as given; the style: 'styled', as it is)
bool StyleLight() { return gStyleOn && !sExact; }
u32 StyleFixed(u32 darkC, u32 styled) {
  if (!gStyleOn || sFn || (sExact && !Col.decor)) return darkC;   // (10.41: Blue Matrix - its few swaps only, these as in 9.32: dark)
  u32 rgb = darkC & 0xFFFFFF, d;
  for (int i = 0; i < 16 && TabGet(rgb, &d); i++) rgb ^= 1u << (i % 3 * 8 + i / 3);
  sMix.put(rgb, styled & 0xFFFFFF);
  StyleCache& e = gStyleCache[(rgb * 2654435761u) >> 22];
  if (e.in == rgb) e.in = 0xFFFFFFFFu;
  if (gStyleLast.in == rgb) gStyleLast.in = 0xFFFFFFFFu;
  return (darkC & 0xFF000000u) | rgb;
}
bool StyleIsSwap(u32 c) { u32 d; return gStyleOn && TabGet(c & 0xFFFFFF, &d); }
u32 MixStyled(u32 a, u32 b, float t) {
  if (t <= 0.f) return a;
  if (t >= 1.f) return b;
  if (!gStyleOn || sFn) return MixColor(a, b, t);
  return StyleFixed(MixRaw(a, b, t), MixRaw(StyleMap(a), StyleMap(b), t));
}
u32 StyleLike(u32 c, u32 like) {
  if (!gStyleOn || sFn) return c;
  u32 rgb = c & 0xFFFFFF, d;
  if (!TabGet(rgb, &d)) return c;
  static const u32 flips[6] = {0x000001, 0x000100, 0x010000, 0x000002, 0x000200, 0x020000};
  for (u32 f : flips) if (!TabGet(rgb ^ f, &d)) { rgb ^= f; break; }
  sMix.put(rgb, StyleMap(like) & 0xFFFFFF);
  StyleCache& e = gStyleCache[(rgb * 2654435761u) >> 22];
  if (e.in == rgb) e.in = 0xFFFFFFFFu;
  if (gStyleLast.in == rgb) gStyleLast.in = 0xFFFFFFFFu;
  return (c & 0xFF000000u) | rgb;
}

u32 StyleUnmap(u32 c) {
  if (!gStyleOn) return c;
  u32 o;
  if (sRev.get(c & 0xFFFFFF, &o)) return (c & 0xFF000000u) | o;
  if (sFn) {   // 10.21: not remembered (the list was cleared) - find the colour the function shows as c (it is smooth and
    u32 x = c & 0xFFFFFF;  //  close to even, so a few steps of "move by what is still off" land on it), and remember it
    for (int it = 0; it < 8; it++) {
      u32 y = sFn(x) & 0xFFFFFF, nx = 0;
      bool done = true;
      for (int sh = 0; sh < 24; sh += 8) {
        int d = (int)((c >> sh) & 255) - (int)((y >> sh) & 255);
        if (d) done = false;
        nx |= (u32)Clamp((int)((x >> sh) & 255) + d, 0, 255) << sh;
      }
      if (done) break;
      x = nx;
    }
    sRev.put(c & 0xFFFFFF, x);
    return (c & 0xFF000000u) | x;
  }
  return c;
}

u32 MixColor(u32 a, u32 b, float t) {
  u32 out = MixRaw(a, b, t);
  if (gStyleOn && !sFn) {   // remember what this mix is in the style: the same mix of the swapped colours
    u32 rgb = out & 0xFFFFFF, dummy;
    if (!TabGet(rgb, &dummy)) {
      sMix.put(rgb, MixRaw(StyleMap(a), StyleMap(b), t) & 0xFFFFFF);
      gStyleLast.in = 0xFFFFFFFFu;
    }
  }
  return out;
}

Rect Rect::intersect(const Rect& o) const {
  int x0 = Max(x, o.x), y0 = Max(y, o.y), x1 = Min(r(), o.r()), y1 = Min(b(), o.b());
  return Rect(x0, y0, Max(0, x1 - x0), Max(0, y1 - y0));
}


// ---------------------------------------------------------------- canvas
void Canvas::resize(int nlw, int nlh, int scaleIndex, float exactScale) {
  si = Clamp(scaleIndex, 0, UI_SCALES - 1);
  sc = kUiScales[si];
  if (exactScale > 0) {
    exactScale = Max(1.f, exactScale);   // (11.10: the smallest font set is 100 %)
    si = 0;
    for (int i = 0; i < UI_SCALES; i++) if (kUiScales[i] <= exactScale + 1e-4f) si = i;
    sc = exactScale;
  }
  lw = nlw; lh = nlh;
  int nw = P((float)nlw), nh = P((float)nlh);
  if (nw == w && nh == h && px) return;
  free(px);
  free(prev);
  w = nw;
  h = nh;
  px = (u32*)calloc((size_t)w * h, 4);
  prev = (u32*)malloc((size_t)w * h * 4);
  memset(prev, 0xFF, (size_t)w * h * 4);   // differs from everything: first frame is fully dirty
  clip = Rect(0, 0, w, h);
  nclip = 0;
}
Rect Canvas::takeDirty() {
  int y0 = -1, y1 = -1, x0 = w, x1 = -1;
  for (int y = 0; y < h; y++) {
    u32* a = px + (size_t)y * w;
    u32* b = prev + (size_t)y * w;
    if (!memcmp(a, b, (size_t)w * 4)) continue;
    if (y0 < 0) y0 = y;
    y1 = y;
    int l = 0, r = w - 1;
    while (l < w && a[l] == b[l]) l++;
    while (r > l && a[r] == b[r]) r--;
    x0 = Min(x0, l);
    x1 = Max(x1, r);
    memcpy(b, a, (size_t)w * 4);
  }
  if (y0 < 0) return Rect(0, 0, 0, 0);
  return Rect(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}

int Canvas::takeDirtyBands(Rect* out, int max) {
  const int band = 24;
  int n = 0;
  for (int y0 = 0; y0 < h; y0 += band) {
    int y1 = Min(h, y0 + band);
    int bx0 = w, bx1 = -1, by0 = -1, by1 = -1;
    for (int y = y0; y < y1; y++) {
      u32* a = px + (size_t)y * w;
      u32* b = prev + (size_t)y * w;
      if (!memcmp(a, b, (size_t)w * 4)) continue;
      int l = 0, r = w - 1;
      while (l < w && a[l] == b[l]) l++;
      while (r > l && a[r] == b[r]) r--;
      bx0 = Min(bx0, l);
      bx1 = Max(bx1, r);
      if (by0 < 0) by0 = y;
      by1 = y;
      memcpy(b + l, a + l, (size_t)(r - l + 1) * 4);
    }
    if (by0 < 0) continue;
    Rect rr(bx0, by0, bx1 - bx0 + 1, by1 - by0 + 1);
    // merge with the previous strip when they line up
    if (n > 0 && out[n - 1].b() == rr.y && abs(out[n - 1].x - rr.x) < 32 && abs(out[n - 1].r() - rr.r()) < 32) {
      Rect& p = out[n - 1];
      int x0 = Min(p.x, rr.x), x1 = Max(p.r(), rr.r());
      p = Rect(x0, p.y, x1 - x0, rr.b() - p.y);
    } else if (n < max) out[n++] = rr;
    else {
      Rect& p = out[n - 1];
      int x0 = Min(p.x, rr.x), x1 = Max(p.r(), rr.r());
      p = Rect(x0, p.y, x1 - x0, rr.b() - p.y);
    }
  }
  return n;
}

void Canvas::pushClip(Rect r) {
  if (nclip < 16) clipStack[nclip++] = clip;
  clip = clip.intersect(toPhys(r));
}
void Canvas::popClip() {
  if (nclip > 0) clip = clipStack[--nclip];
  else clip = Rect(0, 0, w, h);
}

// 11.21: at a UI size between whole multiples (110 / 120 / 125 / 135 %...) the shapes' edges and thin lines are put on
// whole device pixels - drawn where they fell, a 1 px line became a 1.25 px smear over two pixels and edges went soft. At
// 100 / 200 / 300 % nothing moves (they land on whole pixels already).
static inline bool SnapOn(float sc) { return fabsf(sc - roundf(sc)) > 1e-3f; }
static inline float SnapW(float t) { return Max(1.f, roundf(t)); }                                       // a stroke: whole pixels
static inline float SnapC(float v, float w) { return ((int)roundf(w) & 1) ? floorf(v) + 0.5f : roundf(v); }   // its centre line
#include "studio_finish.inc"

void Canvas::studioDial(Rect dest, float value, u32 marker) {
  const int side = Max(dest.w, dest.h);
  const int res = side * sc <= 34 ? 32 : side * sc <= 70 ? 64 : 128;
  sprite(dest, res == 32 ? kStudioDial32 : res == 64 ? kStudioDial64 : kStudioDial128, res, res);
  const float a = (Clamp(value, 0.f, 1.f) - .5f) * 1.5f * kPi;
  const float cx = dest.x + dest.w * .483f, cy = dest.y + dest.h * .374f;
  const float dx = sinf(a) * dest.w * .299f, dy = -cosf(a) * dest.h * .282f;
  const float stroke = Max(1.6f, dest.w * .065f);
  line(cx + dx * .16f, cy + dy * .16f, cx + dx * .92f, cy + dy * .92f, stroke + .8f, 0xFFF9EBD0);
  line(cx + dx * .16f, cy + dy * .16f, cx + dx * .92f, cy + dy * .92f, stroke, marker);
}

static u32 SynthwaveSurface(int x, int y, int w, int h, u32 base) {
  const float nx = x / float(Max(1, w)), ny = y / float(Max(1, h));
  const float horizon = Clamp(1.f - ny, 0.f, 1.f);
  u32 c = MixColor(base, 0xFF32214E, .15f * horizon);
  const int hash = (x * 73856093) ^ (y * 19349663);
  if ((hash & 4095) == 23 || (hash & 2047) == 71) c = MixColor(c, 0xFFB88CFF, .34f);
  if ((y & 7) == 0) c = MixColor(c, 0xFF080512, .10f);
  const float edge = Min(Min(nx, 1.f - nx), Min(ny, 1.f - ny));
  return MixColor(c, 0xFF080512, Clamp((.025f - edge) * 2.4f, 0.f, .06f));
}

void Canvas::fill(Rect r, u32 c) {
  if (Col.studio && r.w >= 32 && r.h >= 15 &&
      (c == Col.topBg || c == Col.bg || c == Col.panel || c == Col.infoBg || c == Col.tabBg ||
       c == Col.toolbarBg || c == Col.headerBg || c == Col.sectionBg || c == Col.sectionHead ||
       c == Col.modBg || c == Col.menuBg || c == Col.listBg)) {
    StudioPanel(*this, r, c);
    return;
  }
  // HiFi panel surfaces share a cool brushed-metal finish. Restrict this to
  // larger opaque surface fills so text, meters, waveform and grid details stay clean.
  const bool synthSurface = Col.synthwave && r.w >= 36 && r.h >= 14 &&
      (c == Col.bg || c == Col.panel || c == Col.panel2 || c == Col.raised || c == Col.raisedHi ||
       c == Col.menuBg || c == Col.infoBg || c == Col.tabBg || c == Col.toolbarBg || c == Col.headerBg ||
       c == Col.sectionBg || c == Col.sectionHead || c == Col.navBg || c == Col.listBg || c == Col.rowLabel || c == Col.padBg);
  if (synthSurface) {
    Rect q = toPhys(r).intersect(clip);
    for (int y = q.y; y < q.b(); ++y) {
      u32* row = px + size_t(y) * w;
      for (int x = q.x; x < q.r(); ++x) row[x] = SynthwaveSurface(x, y, w, h, c);
    }
    return;
  }
  const bool hifiSurface = Col.hifi &&
      (c == Col.bg || c == Col.panel || c == Col.panel2 || c == Col.raised || c == Col.raisedHi ||
       c == Col.menuBg || c == Col.infoBg || c == Col.tabBg || c == Col.toolbarBg || c == Col.headerBg ||
       c == Col.sectionBg || c == Col.sectionHead || c == Col.navBg || c == Col.rulerBg || c == Col.gRulerBg ||
       c == Col.listBg || c == Col.listHover || c == Col.rowLabel || c == Col.rowLabelHover || c == Col.rowLabelSel ||
       c == Col.padBg || c == Col.padHover);
  if (hifiSurface && r.w >= 36 && r.h >= 12) { metal(r, c); return; }
  fillPhys(toPhys(r), c);
}
void Canvas::sprite(Rect r, const u32* image, int imageW, int imageH) {
  if (!image || imageW <= 0 || imageH <= 0 || r.w <= 0 || r.h <= 0) return;
  const Rect full = toPhys(r), q = full.intersect(clip);
  if (q.w <= 0 || q.h <= 0) return;
  for (int y = q.y; y < q.b(); ++y) {
    const int sy = Clamp(((y - full.y) * imageH) / Max(1, full.h), 0, imageH - 1);
    u32* dst = px + (size_t)y * w;
    for (int x = q.x; x < q.r(); ++x) {
      const u32 s = image[sy * imageW + Clamp(((x - full.x) * imageW) / Max(1, full.w), 0, imageW - 1)];
      const int a = int(s >> 24);
      if (!a) continue;
      const u32 d = dst[x];
      const int ia = 255 - a;
      const int sr = (s >> 16) & 255, sg = (s >> 8) & 255, sb = s & 255;
      const int dr = (d >> 16) & 255, dg = (d >> 8) & 255, db = d & 255;
      dst[x] = (Clamp(sr + (dr * ia + 127) / 255, 0, 255) << 16) |
               (Clamp(sg + (dg * ia + 127) / 255, 0, 255) << 8) |
                Clamp(sb + (db * ia + 127) / 255, 0, 255);
    }
  }
}
void Canvas::metal(Rect r, u32 c) {
  if (!Col.hifi || r.w < 8 || r.h < 7) { fill(r, c); return; }
  if (r.w >= 40 && r.h >= 30) {
    fill(Rect(r.x + 3, r.b(), r.w - 1, 2), 0x24000000);
    fill(Rect(r.r(), r.y + 3, 2, r.h - 1), 0x18000000);
  }
  const Rect full = toPhys(r), q = full.intersect(clip);
  if (q.w <= 0 || q.h <= 0) return;
  // Sample the generated brushed-aluminium artwork as a repeating material.
  // The broad ramp adds panel curvature while the source texture supplies the grain.
  u32 shades[181];
  for (int i = 0; i < 181; ++i) {
    int d = i - 90;
    auto ch = [&](int shift) { return Clamp(int((c >> shift) & 255) + d, 0, 255); };
    shades[i] = (ch(16) << 16) | (ch(8) << 8) | ch(0);
  }
  const float inv = 1.f / Max(1, full.h - 1), invScale = 1.f / sc;
  for (int y = q.y; y < q.b(); ++y) {
    float t = (y - full.y) * inv;
    int ramp = (int)(9.f * (1.f - t) - 5.f * t + 5.f * (1.f - fabsf(2.f * t - 1.f)));
    const int ty = (int)(y * invScale) & 255;
    u32* dst = px + y * w;
    for (int x = q.x; x < q.r(); ++x) {
      const int tx = (int)(x * invScale) & 255;
      const int grain = (int)((int(kHifiBrushedLuma[ty * 256 + tx]) - 180) * .8f);
      dst[x] = shades[Clamp(90 + ramp + grain, 0, 180)];
    }
  }
}
void Canvas::hair(Rect r, u32 c, bool atStart) {
  if (!SnapOn(sc) || (r.w != 1 && r.h != 1)) { fill(r, c); return; }
  Rect q = toPhys(r);
  const int t = Max(1, (int)floorf(sc + 0.25f));   // (150 %: 1 px, as light as the grid at 100 %)
  if (r.w == 1) { if (!atStart) q.x = q.r() - t; q.w = t; }   // (at its end: right beside what comes after it; atStart: beside what is before it)
  if (r.h == 1) { if (!atStart) q.y = q.b() - t; q.h = t; }
  fillPhys(q, c);
}
void Canvas::pixmap(int lx, int ly, int pw, int ph, const char* px, u32 c) {
  if (!SnapOn(sc)) {   // whole sizes: each of its pixels a block, as ever
    for (int j = 0; j < ph; j++)
      for (int i = 0; i < pw; i++) {
        int v = px[j * pw + i] - '0';
        if (v > 0) fill(Rect(lx + i, ly + j, 1, 1), WithA(c, (u8)(v * 255 / 9)));
      }
    return;
  }
  // between sizes: each device pixel takes the part of each little pixel it covers (no pixel doubled, none dropped)
  const float ox = (lx + tx) * sc, oy = (ly + ty) * sc;
  const int X0 = (int)floorf(ox), Y0 = (int)floorf(oy), X1 = (int)ceilf(ox + pw * sc), Y1 = (int)ceilf(oy + ph * sc);
  const u32 m = StyleMap(c);
  const float ca = (c >> 24) / 255.f;
  for (int Y = Max(Y0, clip.y); Y < Min(Y1, clip.b()); Y++) {
    const int j0 = Max(0, (int)floorf((Y - oy) / sc)), j1 = Min(ph - 1, (int)floorf((Y + 1 - oy) / sc));
    for (int X = Max(X0, clip.x); X < Min(X1, clip.r()); X++) {
      const int i0 = Max(0, (int)floorf((X - ox) / sc)), i1 = Min(pw - 1, (int)floorf((X + 1 - ox) / sc));
      float a = 0;
      for (int j = j0; j <= j1; j++) {
        const float wy = Min((float)Y + 1, oy + (j + 1) * sc) - Max((float)Y, oy + j * sc);
        if (wy <= 0) continue;
        for (int i = i0; i <= i1; i++) {
          const int v = px[j * pw + i] - '0';
          if (v <= 0) continue;
          const float wx = Min((float)X + 1, ox + (i + 1) * sc) - Max((float)X, ox + i * sc);
          if (wx > 0) a += wx * wy * v / 9.f;
        }
      }
      const int cov = (int)(Min(a, 1.f) * ca * 255.f + 0.5f);
      if (cov > 0) plotRaw(X, Y, m | 0xFF000000u, cov);
    }
  }
}
void Canvas::pbar(float x, float y, float w, float h, u32 c) {
  const int W = Max(1, (int)lroundf(w * sc)), H = Max(1, (int)lroundf(h * sc));
  const int X = (int)lroundf((x + w * 0.5f + tx) * sc - W * 0.5f), Y = (int)lroundf((y + h * 0.5f + ty) * sc - H * 0.5f);   // (by its centre: bars that cross stay centred)
  fillPhys(Rect(X, Y, W, H), c);
}
void Canvas::poly(const float* xy, int n, u32 c) {
  if (n < 3 || n > 32) return;
  float p[64];
  float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
  for (int i = 0; i < n; i++) {
    p[2 * i] = (xy[2 * i] + tx) * sc; p[2 * i + 1] = (xy[2 * i + 1] + ty) * sc;
    x0 = Min(x0, p[2 * i]); x1 = Max(x1, p[2 * i]); y0 = Min(y0, p[2 * i + 1]); y1 = Max(y1, p[2 * i + 1]);
  }
  Rect b((int)floorf(x0), (int)floorf(y0), 0, 0);
  b.w = (int)ceilf(x1) - b.x; b.h = (int)ceilf(y1) - b.y;
  b = b.intersect(clip);
  const u32 m = StyleMap(c);
  for (int py = b.y; py < b.b(); py++)
    for (int px_ = b.x; px_ < b.r(); px_++) {
      int k = 0;
      for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {
          const float qx = px_ + (sx + 0.5f) * 0.25f, qy = py + (sy + 0.5f) * 0.25f;
          bool in = false;
          for (int i = 0, j = n - 1; i < n; j = i++) {
            const float ax = p[2 * i], ay = p[2 * i + 1], bx = p[2 * j], by = p[2 * j + 1];
            if ((ay > qy) != (by > qy) && qx < (bx - ax) * (qy - ay) / (by - ay) + ax) in = !in;
          }
          k += in;
        }
      if (k) plotRaw(px_, py, m, k * 255 / 16);
    }
}
void Canvas::gear(float cx, float cy, float rHole, float rBody, float rOut, float halfW, int teeth, u32 c) {
  cx = (cx + tx) * sc; cy = (cy + ty) * sc; rHole *= sc; rBody *= sc; rOut *= sc; halfW *= sc;
  const float step = 6.2831853f / Max(1, teeth);
  Rect b((int)floorf(cx - rOut - 1), (int)floorf(cy - rOut - 1), 0, 0);
  b.w = (int)ceilf(cx + rOut + 1) - b.x; b.h = (int)ceilf(cy + rOut + 1) - b.y;
  b = b.intersect(clip);
  const u32 m = StyleMap(c);
  for (int py = b.y; py < b.b(); py++)
    for (int px_ = b.x; px_ < b.r(); px_++) {
      int n = 0;
      for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {   // 16 samples a pixel
          const float dx = px_ + (sx + 0.5f) * 0.25f - cx, dy = py + (sy + 0.5f) * 0.25f - cy, r = sqrtf(dx * dx + dy * dy);
          if (r < rHole || r > rOut) continue;
          if (r <= rBody) { n++; continue; }
          float a = atan2f(dx, -dy);
          a -= roundf(a / step) * step;
          if (fabsf(r * sinf(a)) <= halfW) n++;
        }
      if (n) plotRaw(px_, py, m, n * 255 / 16);
    }
}
void Canvas::fillPhys(Rect r, u32 c) {
  r = r.intersect(clip);
  if (r.w <= 0 || r.h <= 0) return;
  int a = c >> 24;
  if (a >= 255) {
    u32 v = StyleMap(c) & 0xFFFFFF;
    for (int y = r.y; y < r.b(); y++) {
      u32* row = px + y * w;
      for (int x = r.x; x < r.r(); x++) row[x] = v;
    }
  } else if (a > 0) {
    c = StyleMap(c);
    for (int y = r.y; y < r.b(); y++)
      for (int x = r.x; x < r.r(); x++) plotRaw(x, y, c, 255);
  }
}

void Canvas::frame(Rect r, u32 c) {
  fill(Rect(r.x, r.y, r.w, 1), c);
  fill(Rect(r.x, r.b() - 1, r.w, 1), c);
  fill(Rect(r.x, r.y + 1, 1, r.h - 2), c);
  fill(Rect(r.r() - 1, r.y + 1, 1, r.h - 2), c);
}

// signed distance to a rounded box centred at (cx,cy) with half size (hx,hy)
static inline float SdRBox(float px, float py, float cx, float cy, float hx, float hy, float r) {
  float qx = fabsf(px - cx) - (hx - r), qy = fabsf(py - cy) - (hy - r);
  float ox = Max(qx, 0.f), oy = Max(qy, 0.f);
  return sqrtf(ox * ox + oy * oy) + Min(Max(qx, qy), 0.f) - r;
}

static inline int Cover(float d) {   // d = signed distance (negative inside), 1 px AA band
  float c = 0.5f - d;
  if (c <= 0) return 0;
  if (c >= 1) return 255;
  return (int)(c * 255.f + 0.5f);
}

// fill one row span [x0,x1) at full coverage
static inline void SpanFill(Canvas* cv, int y, int x0, int x1, u32 c) {
  if (x1 <= x0) return;
  int a = c >> 24;
  u32* row = cv->px + y * cv->w;
  if (a >= 255) {
    u32 v = StyleMap(c) & 0xFFFFFF;
    for (int x = x0; x < x1; x++) row[x] = v;
  } else
    for (int x = x0; x < x1; x++) cv->plot(x, y, c, 255);
}

void Canvas::rrect(float x, float y, float rw, float rh, float rad, u32 c) {
  x += tx; y += ty;
  if (rw <= 0 || rh <= 0) return;
  x *= sc; y *= sc; rw *= sc; rh *= sc; rad *= sc;
  if (SnapOn(sc)) { float x1 = roundf(x + rw), y1 = roundf(y + rh); x = roundf(x); y = roundf(y); rw = Max(1.f, x1 - x); rh = Max(1.f, y1 - y); }
  rad = Min(rad, Min(rw, rh) * 0.5f);
  float cx = x + rw * 0.5f, cy = y + rh * 0.5f, hx = rw * 0.5f, hy = rh * 0.5f;
  Rect b((int)floorf(x), (int)floorf(y), (int)ceilf(x + rw) - (int)floorf(x), (int)ceilf(y + rh) - (int)floorf(y));
  b = b.intersect(clip);
  if (b.w <= 0 || b.h <= 0) return;
  // columns that may need anti-aliasing: the left/right edge bands (corner radius + 1 px)
  int band = (int)ceilf(rad) + 1;
  for (int py = b.y; py < b.b(); py++) {
    float fy = py + 0.5f;
    bool cornerRow = fy - y < rad + 1 || y + rh - fy < rad + 1;
    int lx1 = (int)floorf(x) + (cornerRow ? band : 1), rx0 = (int)ceilf(x + rw) - (cornerRow ? band : 1);
    if (!cornerRow && (fy - y < 1 || y + rh - fy < 1)) { lx1 = b.r(); rx0 = b.r(); }   // fractional top/bottom row
    int sx0 = Max(b.x, lx1), sx1 = Min(b.r(), rx0);
    for (int px_ = b.x; px_ < Min(b.r(), sx0); px_++) {
      int cv_ = Cover(SdRBox(px_ + .5f, fy, cx, cy, hx, hy, rad));
      if (cv_) plot(px_, py, c, cv_);
    }
    if (sx1 > sx0) SpanFill(this, py, sx0, sx1, c);
    for (int px_ = Max(sx0, sx1); px_ < b.r(); px_++) {
      int cv_ = Cover(SdRBox(px_ + .5f, fy, cx, cy, hx, hy, rad));
      if (cv_) plot(px_, py, c, cv_);
    }
  }
}

void Canvas::rrectStroke(float x, float y, float rw, float rh, float rad, float t, u32 c) {
  x += tx; y += ty;
  x *= sc; y *= sc; rw *= sc; rh *= sc; rad *= sc; t *= sc;
  if (SnapOn(sc)) { t = SnapW(t); float x1 = SnapC(x + rw, t), y1 = SnapC(y + rh, t); x = SnapC(x, t); y = SnapC(y, t); rw = x1 - x; rh = y1 - y; }
  rad = Min(rad, Min(rw, rh) * 0.5f);
  float cx = x + rw * 0.5f, cy = y + rh * 0.5f, hx = rw * 0.5f, hy = rh * 0.5f;
  Rect b((int)floorf(x - t), (int)floorf(y - t), (int)(rw + 2 * t) + 2, (int)(rh + 2 * t) + 2);
  b = b.intersect(clip);
  int band = (int)ceilf(rad + t) + 2;
  for (int py = b.y; py < b.b(); py++) {
    float fy = py + .5f;
    bool edgeRow = fy - y < rad + t + 1.5f || y + rh - fy < rad + t + 1.5f;
    if (edgeRow) {   // top / bottom bands: corners per pixel, the straight middle part once per row
      int l1 = Min(b.r(), (int)floorf(x) + band), r0 = Max(l1, (int)ceilf(x + rw) - band);
      for (int px_ = b.x; px_ < l1; px_++) {
        int cv_ = Cover(fabsf(SdRBox(px_ + .5f, fy, cx, cy, hx, hy, rad)) - t * 0.5f);
        if (cv_) plot(px_, py, c, cv_);
      }
      int mid = Cover(fabsf(SdRBox(cx, fy, cx, cy, hx, hy, rad)) - t * 0.5f);
      if (mid)
        for (int px_ = Max(l1, b.x); px_ < Min(r0, b.r()); px_++) plot(px_, py, c, mid);
      for (int px_ = Max(r0, b.x); px_ < b.r(); px_++) {
        int cv_ = Cover(fabsf(SdRBox(px_ + .5f, fy, cx, cy, hx, hy, rad)) - t * 0.5f);
        if (cv_) plot(px_, py, c, cv_);
      }
      continue;
    }
    // middle rows: only near the left and right sides
    int l1 = Min(b.r(), (int)floorf(x) + band), r0 = Max(l1, (int)ceilf(x + rw) - band);
    for (int px_ = b.x; px_ < l1; px_++) {
      int cv_ = Cover(fabsf(SdRBox(px_ + .5f, fy, cx, cy, hx, hy, rad)) - t * 0.5f);
      if (cv_) plot(px_, py, c, cv_);
    }
    for (int px_ = r0; px_ < b.r(); px_++) {
      int cv_ = Cover(fabsf(SdRBox(px_ + .5f, fy, cx, cy, hx, hy, rad)) - t * 0.5f);
      if (cv_) plot(px_, py, c, cv_);
    }
  }
}

void Canvas::line(float x0, float y0, float x1, float y1, float t, u32 c) {
  x0 += tx; x1 += tx; y0 += ty; y1 += ty;
  x0 *= sc; y0 *= sc; x1 *= sc; y1 *= sc; t *= sc;
  if (SnapOn(sc) && (fabsf(x1 - x0) < 1e-3f || fabsf(y1 - y0) < 1e-3f)) {   // level and upright lines: whole pixels
    t = SnapW(t);
    if (fabsf(x1 - x0) < 1e-3f) { x0 = x1 = SnapC(x0, t); y0 = roundf(y0); y1 = roundf(y1); }
    else { y0 = y1 = SnapC(y0, t); x0 = roundf(x0); x1 = roundf(x1); }
  }
  float r = t * 0.5f;
  Rect b((int)floorf(Min(x0, x1) - r - 1), (int)floorf(Min(y0, y1) - r - 1), 0, 0);
  b.w = (int)ceilf(Max(x0, x1) + r + 1) - b.x;
  b.h = (int)ceilf(Max(y0, y1) + r + 1) - b.y;
  b = b.intersect(clip);
  float dx = x1 - x0, dy = y1 - y0, ll = dx * dx + dy * dy;
  for (int py = b.y; py < b.b(); py++)
    for (int px_ = b.x; px_ < b.r(); px_++) {
      float qx = px_ + .5f - x0, qy = py + .5f - y0;
      float h = ll > 0 ? Clamp((qx * dx + qy * dy) / ll, 0.f, 1.f) : 0.f;
      float ex = qx - dx * h, ey = qy - dy * h;
      int cv = Cover(sqrtf(ex * ex + ey * ey) - r);
      if (cv) plot(px_, py, c, cv);
    }
}

void Canvas::circle(float cx, float cy, float r, u32 c) {
  cx += tx; cy += ty;
  cx *= sc; cy *= sc; r *= sc;
  if (SnapOn(sc) && r < 8.f) { float d = Max(1.f, roundf(2 * r)); r = d * 0.5f; cx = SnapC(cx, d); cy = SnapC(cy, d); }   // (a dot: round on the grid)
  Rect b((int)floorf(cx - r - 1), (int)floorf(cy - r - 1), (int)(2 * r) + 3, (int)(2 * r) + 3);
  b = b.intersect(clip);
  float in2 = r > 1 ? (r - 1) * (r - 1) : 0, out2 = (r + 1) * (r + 1);
  for (int py = b.y; py < b.b(); py++)
    for (int px_ = b.x; px_ < b.r(); px_++) {
      float dx = px_ + .5f - cx, dy = py + .5f - cy, d2 = dx * dx + dy * dy;
      if (d2 >= out2) continue;
      if (d2 <= in2) { plot(px_, py, c, 255); continue; }   // solid middle: no square root needed
      int cv = Cover(sqrtf(d2) - r);
      if (cv) plot(px_, py, c, cv);
    }
}

void Canvas::image(float x, float y, float w, float h, const u32* src1, int w1, int h1, const u32* src3, float alpha) {
  if (w <= 0 || h <= 0 || alpha <= 0.f) return;
  float X0 = (x + tx) * sc, Y0 = (y + ty) * sc, W = w * sc, H = h * sc;
  const bool big = src3 && (W > w1 * 1.5f || H > h1 * 1.5f);
  const u32* src = big ? src3 : src1;
  const int sw = big ? w1 * 3 : w1, sh = big ? h1 * 3 : h1;
  if (fabsf(W - sw) < 0.01f && fabsf(H - sh) < 0.01f) { X0 = floorf(X0 + 0.5f); Y0 = floorf(Y0 + 0.5f); }   // its own size: on the pixel grid
  Rect b((int)floorf(X0), (int)floorf(Y0), (int)ceilf(X0 + W) - (int)floorf(X0), (int)ceilf(Y0 + H) - (int)floorf(Y0));
  b = b.intersect(clip);
  if (b.w <= 0 || b.h <= 0) return;
  const float fu = sw / W, fv = sh / H;   // source pixels per screen pixel
  const int nu = Max(1, (int)ceilf(fu)), nv = Max(1, (int)ceilf(fv));
  const int ia = (int)(Clamp(alpha, 0.f, 1.f) * 255.f + 0.5f);
  auto texel = [&](int u, int v) -> u32 { return src[Clamp(v, 0, sh - 1) * sw + Clamp(u, 0, sw - 1)]; };
  for (int py = b.y; py < b.b(); py++)
    for (int px_ = b.x; px_ < b.r(); px_++) {
      float A = 0, R = 0, G = 0, B = 0;
      for (int j = 0; j < nv; j++)
        for (int i = 0; i < nu; i++) {   // a box over the pixel's footprint, each sample bilinear
          float u = (px_ + (i + 0.5f) / nu - X0) * fu - 0.5f, v = (py + (j + 0.5f) / nv - Y0) * fv - 0.5f;
          if (u < -0.5f || v < -0.5f || u > sw - 0.5f || v > sh - 0.5f) continue;
          int u0 = (int)floorf(u), v0 = (int)floorf(v);
          float du = u - u0, dv = v - v0;
          const u32 q[4] = {texel(u0, v0), texel(u0 + 1, v0), texel(u0, v0 + 1), texel(u0 + 1, v0 + 1)};
          const float wq[4] = {(1 - du) * (1 - dv), du * (1 - dv), (1 - du) * dv, du * dv};
          for (int k = 0; k < 4; k++) {
            float a = (q[k] >> 24) * wq[k];
            A += a; R += a * ((q[k] >> 16) & 255); G += a * ((q[k] >> 8) & 255); B += a * (q[k] & 255);
          }
        }
      const float n = (float)(nu * nv);
      if (A <= 0.f) continue;
      const u32 col = 0xFF000000u | ((u32)(R / A + 0.5f) << 16) | ((u32)(G / A + 0.5f) << 8) | (u32)(B / A + 0.5f);
      const int cover = (int)(A / n * ia / 255.f + 0.5f);
      if (cover > 0) plotRaw(px_, py, col, Min(cover, 255));
    }
}

void Canvas::ring(float cx, float cy, float r, float t, u32 c) {
  cx += tx; cy += ty;
  cx *= sc; cy *= sc; r *= sc; t *= sc;
  Rect b((int)floorf(cx - r - t), (int)floorf(cy - r - t), (int)(2 * (r + t)) + 3, (int)(2 * (r + t)) + 3);
  b = b.intersect(clip);
  for (int py = b.y; py < b.b(); py++)
    for (int px_ = b.x; px_ < b.r(); px_++) {
      float dx = px_ + .5f - cx, dy = py + .5f - cy;
      float dd = dx * dx + dy * dy, lo = Max(0.f, r - t * 0.5f - 1.f), hi = r + t * 0.5f + 1.f;
      if (dd < lo * lo || dd > hi * hi) continue;
      int cv = Cover(fabsf(sqrtf(dd) - r) - t * 0.5f);
      if (cv) plot(px_, py, c, cv);
    }
}

void Canvas::arc(float cx, float cy, float r, float t, float a0, float a1, u32 c) {
  cx += tx; cy += ty;
  cx *= sc; cy *= sc; r *= sc; t *= sc;
  if (a1 < a0) Swap(a0, a1);
  if (a1 - a0 < 0.0001f) return;
  float ht = t * 0.5f;
  // end points (rounded caps)
  float e0x = cx + sinf(a0) * r, e0y = cy - cosf(a0) * r;
  float e1x = cx + sinf(a1) * r, e1y = cy - cosf(a1) * r;
  Rect b((int)floorf(cx - r - t - 1), (int)floorf(cy - r - t - 1), (int)(2 * (r + t)) + 4, (int)(2 * (r + t)) + 4);
  b = b.intersect(clip);
  for (int py = b.y; py < b.b(); py++)
    for (int px_ = b.x; px_ < b.r(); px_++) {
      float dx = px_ + .5f - cx, dy = py + .5f - cy;
      float dist = sqrtf(dx * dx + dy * dy);
      if (fabsf(dist - r) > ht + 1.f) continue;   // nowhere near the ring
      float ang = atan2f(dx, -dy);   // 0 at 12 o'clock, clockwise positive, -pi..pi
      float d;
      // is the angle inside [a0,a1] (allowing wrap)?
      bool inside = false;
      for (int k = -1; k <= 1 && !inside; k++) {
        float aa = ang + k * 2 * kPi;
        if (aa >= a0 && aa <= a1) inside = true;
      }
      if (inside) d = fabsf(dist - r) - ht;
      else {
        float ax = px_ + .5f - e0x, ay = py + .5f - e0y, bx = px_ + .5f - e1x, by = py + .5f - e1y;
        d = sqrtf(Min(ax * ax + ay * ay, bx * bx + by * by)) - ht;
      }
      int cv = Cover(d);
      if (cv) plot(px_, py, c, cv);
    }
}

void Canvas::tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c) {
  x0 += tx; x1 += tx; x2 += tx; y0 += ty; y1 += ty; y2 += ty;
  x0 *= sc; y0 *= sc; x1 *= sc; y1 *= sc; x2 *= sc; y2 *= sc;
  // make it counter-clockwise-consistent
  float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
  if (area < 0) { Swap(x1, x2); Swap(y1, y2); }
  Rect b((int)floorf(Min(x0, Min(x1, x2)) - 1), (int)floorf(Min(y0, Min(y1, y2)) - 1), 0, 0);
  b.w = (int)ceilf(Max(x0, Max(x1, x2)) + 1) - b.x;
  b.h = (int)ceilf(Max(y0, Max(y1, y2)) + 1) - b.y;
  b = b.intersect(clip);
  float ex[3] = {x1 - x0, x2 - x1, x0 - x2}, ey[3] = {y1 - y0, y2 - y1, y0 - y2};
  float ox[3] = {x0, x1, x2}, oy[3] = {y0, y1, y2};
  float len[3];
  for (int i = 0; i < 3; i++) len[i] = sqrtf(ex[i] * ex[i] + ey[i] * ey[i]) + 1e-6f;
  for (int py = b.y; py < b.b(); py++)
    for (int px_ = b.x; px_ < b.r(); px_++) {
      float d = -1e9f;
      for (int i = 0; i < 3; i++) {
        // signed distance to edge line (positive outside)
        float s = -((px_ + .5f - ox[i]) * ey[i] - (py + .5f - oy[i]) * ex[i]) / len[i];
        d = Max(d, -s);
      }
      int cv = Cover(d);
      if (cv) plot(px_, py, c, cv);
    }
}

// UTF-8 decode one code point
static unsigned NextCp(const char*& s) {
  const u8* p = (const u8*)s;
  unsigned c = *p++;
  if (c >= 0xC0 && c < 0xE0 && (*p & 0xC0) == 0x80) { c = ((c & 0x1F) << 6) | (*p++ & 0x3F); }
  else if (c >= 0xE0 && c < 0xF0 && (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) { c = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F); p += 2; }
  else if (c >= 0xF0 && (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) { c = '?'; p += 3; }
  else if (c >= 0x80) c = '?';
  s = (const char*)p;
  // common typographic characters mapped to Latin-1 look-alikes
  if (c == 0x2013 || c == 0x2014) c = '-';
  else if (c == 0x2018 || c == 0x2019) c = '\'';
  else if (c == 0x201C || c == 0x201D) c = '"';
  else if (c > 255) c = '?';
  return c;
}

// the glyph atlas (all UI sizes), unpacked on first use
const FontInfo& Fnt(int f) { return kFonts[f]; }

static const u8* Atlas(bool studio) {
  static u8* normal = nullptr;
  static u8* studioData = nullptr;
  u8*& a = studio ? studioData : normal;
  if (a) return a;
  const int w = studio ? StudioType::kAtlasW : kAtlasW;
  const int h = studio ? StudioType::kAtlasH : kAtlasH;
  const unsigned char* src = studio ? StudioType::kAtlasRLE : kAtlasRLE;
  const size_t n = studio ? sizeof(StudioType::kAtlasRLE) : sizeof(kAtlasRLE);
  const size_t cap = (size_t)w * h;
  u8* d = (u8*)calloc(cap, 1);
  size_t o = 0;
  for (size_t i = 0; i < n && o < cap; i++) {
    if (src[i] == 0 && i + 1 < n) { o += src[++i]; continue; }
    d[o++] = src[i];
  }
  a = d;
  return a;
}

#ifdef _WIN32
// 10.62: on Windows the text is drawn as designed draws its own - Windows' Tahoma through Direct2D / DirectWrite, grey
// edges (editor_win.cpp). Each UI size's faces are drawn once, the first time that size shows text. 11.12: the advances are
// the hinted face's whole-pixel ones (advOf); if any are missing, every face keeps the bundled ones. When Windows can't
// (no Tahoma, no Direct2D): the bundled faces.
struct SysSheet { bool tried = false, ok = false; u8* px = nullptr; int w = 0; SysGlyph g[FONT_COUNT][191] = {}; };
static SysSheet* SysFor(int si) {
  static SysSheet sheets[UI_SCALES];
  SysSheet& s = sheets[si];
  if (!s.tried) {
    s.tried = true;
    float px[FONT_COUNT]; int asc[FONT_COUNT];
    for (int f = 0; f < FONT_COUNT; f++) { px[f] = kFacePx[f] * kUiScales[si]; asc[f] = kFontsS[si][f].asc; }
    unsigned cps[191];
    for (int i = 0; i < 191; i++) cps[i] = i < 95 ? 32 + i : 160 + (i - 95);
    const double t0 = NowSeconds();
    s.ok = DrawSysFaces(px, kFaceBold, asc, FONT_COUNT, 191, cps, &s.g[0][0], &s.px, &s.w);
    HeistLog("text at %d %%: %s (%.0f ms)", (int)(kUiScales[si] * 100 + 0.5f), s.ok ? "Windows' Tahoma (Direct2D)" : "the bundled faces",
             (NowSeconds() - t0) * 1000.0);
  }
  return s.ok ? &s : nullptr;
}
#endif

// 10.23: readability (Bricks, Arcade): contrast of two shown colours (WCAG), and the guard that keeps a line of text readable
static float RelLum(u32 c) {
  auto ch = [](u32 v) { float s = v / 255.f; return s <= 0.04045f ? s / 12.92f : powf((s + 0.055f) / 1.055f, 2.4f); };
  return 0.2126f * ch((c >> 16) & 255) + 0.7152f * ch((c >> 8) & 255) + 0.0722f * ch(c & 255);
}
float ShownContrast(u32 a, u32 b) {
  float la = RelLum(a & 0xFFFFFF), lb = RelLum(b & 0xFFFFFF);
  return la > lb ? (la + 0.05f) / (lb + 0.05f) : (lb + 0.05f) / (la + 0.05f);
}
u32 InkOnShown(u32 shown) {   // (bg as drawn on the canvas already)
  return ShownContrast(StyleMap(Col.inkDark), shown) >= ShownContrast(StyleMap(Col.inkLight), shown) ? Col.inkDark : Col.inkLight;
}
u32 InkOn(u32 bg) {   // the skin's dark or light ink, whichever reads better on bg (as shown)
  u32 sb = StyleMap(bg);
  return ShownContrast(StyleMap(Col.inkDark), sb) >= ShownContrast(StyleMap(Col.inkLight), sb) ? Col.inkDark : Col.inkLight;
}
// c (shown) about to be drawn over what is already there: if it would read under 3:1, it is moved toward the skin's dark or
// light ink - only as far as needed (see below), so a coloured or dimmed label keeps its colour family
int gTextDim = 0;
static u32 GuardInk(const Canvas& cv, Rect pr, u32 c, bool dim) {
  pr = pr.intersect(cv.clip).intersect(Rect(0, 0, cv.w, cv.h));
  if (pr.w < 2 || pr.h < 2) return c;
  u32 smp[15]; int n = 0;
  for (int j = 0; j < 3; j++)
    for (int i = 0; i < 5; i++) smp[n++] = cv.px[(pr.y + pr.h * (2 * j + 1) / 6) * cv.w + pr.x + pr.w * (2 * i + 1) / 10];
  u32 bg = smp[0]; int best = 0;   // (the most common sample: what is behind the text)
  for (int i = 0; i < n; i++) { int k = 0; for (int j = 0; j < n; j++) k += smp[j] == smp[i]; if (k > best) { best = k; bg = smp[i]; } }
  const float a = (c >> 24) / 255.f;
  const u32 eff = MixRaw(0xFF000000 | bg, c | 0xFF000000, a);
  if (ShownContrast(eff, bg) >= 3.f) return c;
  const u32 dk = StyleMap(Col.inkDark), lt = StyleMap(Col.inkLight);
  const u32 alt = ShownContrast(dk, bg) >= ShownContrast(lt, bg) ? dk : lt;
  // (a label drawn as disabled or faint on purpose - gTextDim, or the skin's textFaint - comes up to about 3.2:1 and
  //  stays dimmer than the rest; any other label comes up to about 5:1)
  const float target = dim ? 3.2f : 5.f;
  u32 out = alt;
  for (int k = 1; k <= 20; k++) {
    u32 m = MixRaw(eff, alt, k * 0.05f);
    if (ShownContrast(m, bg) >= target) { out = m; break; }
  }
  return 0xFF000000 | (out & 0xFFFFFF);
}

// 11.12: a glyph's advance (px at this UI size) - the system face's own where it has one (hinted text keeps its spacing)
float Canvas::advOf(int font, int gi) const {
#ifdef _WIN32
  const SysSheet* sys = SysFor(si);
  if (sys && sys->g[font][gi].adv > 0) return sys->g[font][gi].adv;
#endif
  return kFontsS[si][font].g[gi].adv;
}

float Canvas::text(int font, float x, int y, const char* s, u32 c, float slant, float tracking) {
  const FontInfo& f = kFontsS[si][font];
  const u8* atlas = Atlas(false);
  int aw = kAtlasW;
#ifdef _WIN32
  const SysSheet* sys = Col.studio ? nullptr : SysFor(si);
  if (sys) { atlas = sys->px; aw = sys->w; }
#endif
  float pen = (x + tx) * sc, x0 = pen;
  int py = P((float)(y + ty));
  const bool dim = gTextDim || c == Col.textFaint;
  c = StyleMap(c);
  if (Col.readGuard && *s) {   // 10.23 (Bricks, Arcade): never unreadable on what is behind it
    float wd = textWidth(font, s, tracking) * sc;
    int lhp = P((float)lineHeight(font));
    c = GuardInk(*this, Rect((int)pen, py, Max(2, (int)wd), Max(2, lhp)), c, dim);
  }
  while (*s) {
    unsigned cp = NextCp(s);
    const int gi = GlyphIndex(cp);
    const GlyphInfo& g = f.g[gi];
    SysGlyph sg = {g.x, g.y, g.w, g.h, g.ox, g.oy};
#ifdef _WIN32
    if (sys) sg = sys->g[font][gi];
#endif
    if (sg.w > 0) {
      int gx = (int)floorf(pen + 0.5f) + sg.ox, gy = py + sg.oy;
      if (slant != 0.f) {
        for (int yy = Max(gy, clip.y); yy < Min(gy + sg.h, clip.b()); ++yy) {
          const float offset = (py + f.asc - yy) * slant;
          const int shift = (int)floorf(offset);
          const int weight = (int)lroundf((offset - shift) * 256.f);
          const int left = gx + shift;
          const u8* src = atlas + (sg.y + yy - gy) * aw + sg.x;
          for (int xx = Max(left, clip.x); xx < Min(left + sg.w + 1, clip.r()); ++xx) {
            const int index = xx - left;
            const int a = index < sg.w ? src[index] : 0;
            const int b = index > 0 ? src[index - 1] : 0;
            const int alpha = (a * (256 - weight) + b * weight + 128) >> 8;
            if (alpha) plotRaw(xx, yy, c, alpha);
          }
        }
      } else {
        Rect gr(gx, gy, sg.w, sg.h);
        Rect cr = gr.intersect(clip);
        for (int yy = cr.y; yy < cr.b(); yy++) {
          const u8* src = atlas + (sg.y + yy - gy) * aw + sg.x + (cr.x - gx);
          for (int xx = cr.x; xx < cr.r(); xx++, src++)
            if (*src) plotRaw(xx, yy, c, *src);
        }
      }
    }
    pen += advOf(font, gi) + (*s ? tracking * sc : 0.f);
  }
  return (pen - x0) / sc;
}

float Canvas::textWidth(int font, const char* s, float tracking) {
  float w = 0;
  while (*s) {
    w += advOf(font, GlyphIndex(NextCp(s)));
    if (*s) w += tracking * sc;
  }
  return w / sc;
}

void Canvas::textBox(int font, Rect r, const char* s, u32 c, int align) {
  // 11.11: the clip reaches down by the face's descent - the tails of g, p, y were cut in the 12 px caption boxes
  // ("Drag Edits", "Playback"; at every UI scaling step)
  Rect cr = r;
  cr.h += Fnt(font).desc;
  int lh = lineHeight(font);
  int y = r.y + (r.h - lh) / 2 + (!Col.studio && Fnt(font).desc > 2 ? 1 : 0);
  float tw = textWidth(font, s);
  if (tw <= r.w) {
    float x = align == ALIGN_LEFT ? r.x : (align == ALIGN_CENTER ? r.x + (r.w - tw) * 0.5f : r.r() - tw);
    pushClip(cr);
    text(font, floorf(x), y, s, c);
    popClip();
    return;
  }
  // ellipsise
  const char* dots = "...";
  float dw = textWidth(font, dots);
  char buf[512];
  int n = 0;
  float w = 0;
  const char* p = s;
  while (*p && n < 500) {
    const char* q = p;
    unsigned cp = NextCp(q);
    float aw = advOf(font, GlyphIndex(cp)) / sc;
    if (w + aw + dw > r.w) break;
    while (p < q) buf[n++] = *p++;
    w += aw;
  }
  buf[n] = 0;
  pushClip(cr);
  float x = align == ALIGN_RIGHT ? r.r() - (w + dw) : (align == ALIGN_CENTER ? r.x + (r.w - w - dw) * 0.5f : r.x);
  x += text(font, floorf(x), y, buf, c);
  text(font, x, y, dots, c);
  popClip();
}

// ---------------------------------------------------------------- icons
void DrawIcon(Canvas* cv, int icon, float x, float y, float s, u32 c) {
  float cx = x + s * 0.5f, cy = y + s * 0.5f, u = s / 16.f;
  switch (icon) {
    case ICON_CROSSHAIR:
      cv->ring(cx, cy, 3 * u, 1.2f * u, c);
      cv->line(cx - 6 * u, cy, cx - 2 * u, cy, 1.4f * u, c);
      cv->line(cx + 2 * u, cy, cx + 6 * u, cy, 1.4f * u, c);
      cv->line(cx, cy - 6 * u, cx, cy - 2 * u, 1.4f * u, c);
      cv->line(cx, cy + 2 * u, cx, cy + 6 * u, 1.4f * u, c);
      break;
    case ICON_IBEAM:
      cv->line(cx, cy - 5 * u, cx, cy + 5 * u, 1.6f * u, c);
      cv->line(cx - 2.5f * u, cy - 5 * u, cx + 2.5f * u, cy - 5 * u, 1.6f * u, c);
      cv->line(cx - 2.5f * u, cy + 5 * u, cx + 2.5f * u, cy + 5 * u, 1.6f * u, c);
      break;
    case ICON_MARQUEE:
      for (int i = 0; i < 3; ++i) {
        const float d = (-5.f + i * 4.f) * u;
        cv->line(cx + d, cy - 5 * u, cx + d + 2 * u, cy - 5 * u, 1.4f * u, c);
        cv->line(cx + d, cy + 5 * u, cx + d + 2 * u, cy + 5 * u, 1.4f * u, c);
        cv->line(cx - 5 * u, cy + d, cx - 5 * u, cy + d + 2 * u, 1.4f * u, c);
        cv->line(cx + 5 * u, cy + d, cx + 5 * u, cy + d + 2 * u, 1.4f * u, c);
      }
      break;
    case ICON_CUT:
      cv->ring(cx - 3.8f * u, cy + 3.8f * u, 2.1f * u, 1.2f * u, c);
      cv->ring(cx + 3.8f * u, cy + 3.8f * u, 2.1f * u, 1.2f * u, c);
      cv->line(cx - 2.5f * u, cy + 2.2f * u, cx + 4.8f * u, cy - 5.8f * u, 1.4f * u, c);
      cv->line(cx + 2.5f * u, cy + 2.2f * u, cx - 4.8f * u, cy - 5.8f * u, 1.4f * u, c);
      break;
    case ICON_COPY:
      cv->line(cx - 2 * u, cy - 5 * u, cx - 2 * u, cy - 6 * u, 1.3f * u, c);
      cv->line(cx - 2 * u, cy - 6 * u, cx + 5.5f * u, cy - 6 * u, 1.3f * u, c);
      cv->line(cx + 5.5f * u, cy - 6 * u, cx + 5.5f * u, cy + 2 * u, 1.3f * u, c);
      cv->line(cx + 5.5f * u, cy + 2 * u, cx + 4 * u, cy + 2 * u, 1.3f * u, c);
      cv->rrectStroke(cx - 5.5f * u, cy - 3.5f * u, 8.5f * u, 9.5f * u, 0.6f * u, 1.3f * u, c);
      break;
    case ICON_PASTE:
      cv->rrectStroke(cx - 5 * u, cy - 4.5f * u, 10 * u, 10.5f * u, 0.8f * u, 1.3f * u, c);
      cv->rrect(cx - 2.5f * u, cy - 6 * u, 5 * u, 3 * u, 0.8f * u, c);
      cv->line(cx - 2.5f * u, cy + 0.5f * u, cx + 2.5f * u, cy + 0.5f * u, 1.1f * u, c);
      cv->line(cx - 2.5f * u, cy + 3 * u, cx + 2.5f * u, cy + 3 * u, 1.1f * u, c);
      break;
    case ICON_DELETE:
      cv->line(cx - 4 * u, cy - 4 * u, cx + 4 * u, cy + 4 * u, 1.7f * u, c);
      cv->line(cx + 4 * u, cy - 4 * u, cx - 4 * u, cy + 4 * u, 1.7f * u, c);
      break;
    case ICON_UP:   // arrow up-left (parent folder), the same as the classic look's
      cv->line(cx - 4 * u, cy - 4 * u, cx + 4 * u, cy + 4 * u, 1.4f, c);
      cv->line(cx - 4 * u, cy - 4 * u, cx + 2 * u, cy - 4 * u, 1.4f, c);
      cv->line(cx - 4 * u, cy - 4 * u, cx - 4 * u, cy + 2 * u, 1.4f, c);
      break;
    case ICON_FOLDER:
      cv->rrect(cx - 6 * u, cy - 4 * u, 5 * u, 3 * u, 1 * u, c);
      cv->rrect(cx - 6 * u, cy - 3 * u, 12 * u, 8 * u, 1.2f * u, c);
      break;
    case ICON_WAVE:
      for (int i = 0; i < 7; i++) {
        static const float hh[7] = {2, 5, 8, 4, 6, 3, 1.5f};
        float xx = cx - 6 * u + i * 2 * u;
        cv->line(xx, cy - hh[i] * 0.5f * u, xx, cy + hh[i] * 0.5f * u, 1.3f, c);
      }
      break;
    case ICON_STAR:
    case ICON_STAR_ON: {
      float pts[10][2];
      for (int i = 0; i < 10; i++) {
        float a = i * kPi / 5, r = (i & 1) ? 2.6f * u : 6.2f * u;
        pts[i][0] = cx + sinf(a) * r;
        pts[i][1] = cy + 0.6f * u - cosf(a) * r;
      }
      if (icon == ICON_STAR_ON) {
        for (int i = 0; i < 10; i++) cv->tri(cx, cy + 0.6f * u, pts[i][0], pts[i][1], pts[(i + 1) % 10][0], pts[(i + 1) % 10][1], c);
      } else {
        for (int i = 0; i < 10; i++) cv->line(pts[i][0], pts[i][1], pts[(i + 1) % 10][0], pts[(i + 1) % 10][1], 1.2f, c);
      }
      break;
    }
    case ICON_PLAY: cv->tri(cx - 3.5f * u, cy - 5 * u, cx - 3.5f * u, cy + 5 * u, cx + 5 * u, cy, c); break;
    case ICON_SPEAKER:
      cv->rrect(cx - 6 * u, cy - 2.5f * u, 3 * u, 5 * u, 0.5f, c);
      cv->tri(cx - 4 * u, cy - 2.5f * u, cx - 4 * u, cy + 2.5f * u, cx + 1 * u, cy + 6 * u, c);
      cv->tri(cx - 4 * u, cy - 2.5f * u, cx + 1 * u, cy - 6 * u, cx + 1 * u, cy + 6 * u, c);
      cv->arc(cx + 1 * u, cy, 3.5f * u, 1.2f, kPi * 0.25f, kPi * 0.75f, c);
      cv->arc(cx + 1 * u, cy, 6 * u, 1.2f, kPi * 0.25f, kPi * 0.75f, c);
      break;
    case ICON_PLACES:   // three stacked bars
      for (int i = -1; i <= 1; i++) cv->line(cx - 5 * u, cy + i * 4 * u, cx + 5 * u, cy + i * 4 * u, 1.4f, c);
      break;
    case ICON_DRIVE:
      cv->rrectStroke(cx - 6 * u, cy - 3 * u, 12 * u, 6 * u, 1.5f * u, 1.2f, c);
      cv->circle(cx + 3.5f * u, cy, 1 * u, c);
      break;
    case ICON_HOME:
      cv->line(cx - 6 * u, cy - 0.5f * u, cx, cy - 6 * u, 1.3f, c);
      cv->line(cx, cy - 6 * u, cx + 6 * u, cy - 0.5f * u, 1.3f, c);
      cv->rrectStroke(cx - 4 * u, cy - 1 * u, 8 * u, 7 * u, 0.5f, 1.2f, c);
      break;
    case ICON_REVERSE:
      cv->line(cx + 6 * u, cy, cx - 5 * u, cy, 1.4f, c);
      cv->tri(cx - 6.5f * u, cy, cx - 2 * u, cy - 3.5f * u, cx - 2 * u, cy + 3.5f * u, c);
      break;
    case ICON_LEARN:   // a key / MIDI dot ring
      cv->ring(cx, cy, 5 * u, 1.3f, c);
      cv->circle(cx, cy, 1.8f * u, c);
      break;
    case ICON_CHEVRON_DOWN:
      cv->line(cx - 3.5f * u, cy - 1.5f * u, cx, cy + 2 * u, 1.3f, c);
      cv->line(cx, cy + 2 * u, cx + 3.5f * u, cy - 1.5f * u, 1.3f, c);
      break;
    case ICON_TRI_UP: cv->tri(cx - 4 * u, cy + 2.5f * u, cx + 4 * u, cy + 2.5f * u, cx, cy - 3 * u, c); break;
    case ICON_TRI_DOWN: cv->tri(cx - 4 * u, cy - 2.5f * u, cx + 4 * u, cy - 2.5f * u, cx, cy + 3 * u, c); break;
    case ICON_REFRESH:
      cv->arc(cx, cy, 5 * u, 1.4f, kPi * 0.1f, kPi * 1.6f, c);
      cv->tri(cx + 0.5f * u, cy - 7.5f * u, cx + 0.5f * u, cy - 2.5f * u, cx + 4.5f * u, cy - 5 * u, c);
      break;
    case ICON_GEAR:
      { cv->gear(cx, cy, 2.7f * u, 4.7f * u, 7.4f * u, 1.35f * u, 8, c); break; }   // (11.21: other sizes - one smooth shape)
      for (int i = 0; i < 8; i++) {
        float a = i * kPi / 4;
        cv->line(cx + sinf(a) * 4 * u, cy - cosf(a) * 4 * u, cx + sinf(a) * 6.5f * u, cy - cosf(a) * 6.5f * u, 2.2f * u, c);
      }
      cv->ring(cx, cy, 4 * u, 2 * u, c);
      break;
    case ICON_STOP: cv->rrect(cx - 4.5f * u, cy - 4.5f * u, 9 * u, 9 * u, 1.2f * u, c); break;
    case ICON_POWER:   // 9.50: the chain power button (a ring open at the top, a bar through the gap)
      cv->arc(cx, cy + 0.5f * u, 4.5f * u, 1.4f, kPi * 0.22f, kPi * 1.78f, c);
      cv->line(cx, cy - 5.5f * u, cx, cy - 0.5f * u, 1.4f, c);
      break;
    case ICON_MORE:
      for (int i = -1; i <= 1; i++) cv->circle(cx + i * 4.5f * u, cy, 1.4f * u, c);
      break;
    case ICON_CHEVRON_RIGHT:
      cv->line(cx - 1.5f * u, cy - 3.5f * u, cx + 2 * u, cy, 1.3f, c);
      cv->line(cx + 2 * u, cy, cx - 1.5f * u, cy + 3.5f * u, 1.3f, c);
      break;
    case ICON_CHEVRON_LEFT:   // 9.52
      cv->line(cx + 1.5f * u, cy - 3.5f * u, cx - 2 * u, cy, 1.3f, c);
      cv->line(cx - 2 * u, cy, cx + 1.5f * u, cy + 3.5f * u, 1.3f, c);
      break;
  }
}

// ---------------------------------------------------------------- widgets
// Menu layout. Items: "-" separator, leading '!' disabled, then \x02 ticked, \x03 highlighted, ">Name" opens a sub-menu that runs to the next "<".
// Long menus use shorter rows so they fit the window.
void (*gMenuIcon)(Canvas* cv, int icon, Rect r, u32 c) = nullptr;
// 9.74 (as designed): the colour-label grid, row by row (cell 0: none)
const u32 gMenuColours[64] = {
  0, 0xFF242424, 0xFF585858, 0xFF8A8A8A, 0xFFB1B1B1, 0xFFCFCFCF, 0xFFE7E7E7, 0xFFF5F5F5,
  0xFF0080FF, 0xFF2576C6, 0xFF3D71A4, 0xFF4B6C8D, 0xFF5A7188, 0xFF475767, 0xFF174F87, 0xFF063563,
  0xFF9600FF, 0xFF8018C9, 0xFFDAA6FF, 0xFF7D33B0, 0xFF7D4D9E, 0xFF694A7F, 0xFF4A2C5F, 0xFF3F1959,
  0xFFEA0707, 0xFFEE4141, 0xFFEF9D9D, 0xFFB13B3B, 0xFF931616, 0xFF823535, 0xFF4E0C0C, 0xFF451616,
  0xFF0EDAEC, 0xFF55D1DC, 0xFF88D7DE, 0xFFBCEBEF, 0xFF7EB9BE, 0xFF39A3AD, 0xFF0F95A1, 0xFF08575E,
  0xFF12F06B, 0xFF47D47F, 0xFF81DEA6, 0xFFABE8C3, 0xFF5AA176, 0xFF328F57, 0xFF12803E, 0xFF06672D,
  0xFFF2DF0F, 0xFFE2D547, 0xFFE2D971, 0xFFE5E0A3, 0xFFCCC03C, 0xFFA09B5F, 0xFF998E13, 0xFF645D09,
  0xFFF48111, 0xFFE0954C, 0xFFEAB683, 0xFFBC8D5F, 0xFFC9792B, 0xFFBD630B, 0xFF9F5813, 0xFF79430E};
static const int kGridPitch = 14, kGridH = 8 * kGridPitch + 6;   // the colour grid: 12 px swatches 2 px apart
static const int kMenuRowsMax = 192;   // (9.79: a level's rows; the Learn menu's host list has 131)
static int MenuRowH(const Menu& m) {
  int top = 0, depth = 0;
  bool pics = false;
  for (int k = 0; k < m.items.n; k++) {
    const char* t = m.items[k].c();
    if (t[0] == 1) pics = true;
    if (t[0] == '<' && !t[1]) { depth--; continue; }
    if (depth == 0) top++;
    if (t[0] == '>') depth++;
  }
  if (Col.hstyle) return top > 41 ? 16 : pics ? 22 : 20;   // classic: 20 px rows (9.74: 22 beside pictures, as designed)
  return top > 26 ? 18 : 22;
}
// rows of one level: indices of the items shown (start = first item of the level)
static int MenuLevel(const Menu& m, int start, int* rows, int maxRows) {
  int n = 0, depth = 0;
  for (int k = start; k < m.items.n; k++) {
    const char* t = m.items[k].c();
    if (t[0] == '<' && !t[1]) { if (depth == 0) break; depth--; continue; }
    if (depth == 0 && n < maxRows) rows[n++] = k;
    if (t[0] == '>') depth++;
  }
  return n;
}
static int MenuHeight(const Menu& m, const int* rows, int n, int ih) {
  int h = Col.hstyle ? 8 : 6;   // (9.75: the classic rows 3 px inside the border, above and below, as designed)
  for (int i = 0; i < n; i++) h += m.items[rows[i]] == "-" ? (Col.hstyle ? 20 : 7) : m.items[rows[i]] == "=" ? 20 : m.items[rows[i]].c()[0] == 5 ? kGridH : ih;
  return h;
}
// 9.75 (as designed): a level where nothing is ticked keeps no room for the tick - its names start 7 px in
static bool LevelTicks(const Menu& m, const int* rows, int n) {
  if (m.tickRoom && n > 0 && rows[0] == 0) return true;   // (9.75: the effects' device menu keeps it, as designed)
  for (int i = 0; i < n; i++) {
    const char* t = m.items[rows[i]].c();
    if (rows[i] == m.checked) return true;
    if (t[0] == '>') t++;
    if (t[0] == '!') t++;
    if (t[0] == 2 || t[0] == 3 || t[0] == 1) return true;   // (a mark or a picture keeps the room too)
  }
  return false;
}
static Rect MenuRect(const Menu& m, int x, int y, const int* rowsShown, int nShown, int ih, int cw, int ch, int level = -1) {
  // 9.79: a scrolled level is as wide as all its rows (only its height is cut)
  const int* rows = rowsShown - (level >= 0 && level < 3 ? m.scrollL[level] : 0);
  int n = nShown + (level >= 0 && level < 3 ? m.scrollMax[level] : 0);
  int w = Col.hstyle ? 0 : 120;
  (void)cw;
  if (Col.hstyle) {   // classic: the text's own width plus its margins (9.74: of this level's items only)
    int lw = 0;
    bool arrows = false;
    for (int i = 0; i < n; i++) if (m.items[rows[i]].c()[0] == '>') arrows = true;
    for (int i = 0; i < n; i++) {
      int iw = rows[i] < m.itemW.n ? m.itemW[rows[i]] : m.w;
      // 10.12 (as designed): a level with a sub-menu keeps the arrow's room on every row (measured: 20 px)
      if (arrows && rows[i] < m.itemW.n && m.itemW[rows[i]] > 0) iw += m.items[rows[i]].c()[0] == '>' ? 5 : 20;
      lw = Max(lw, iw);
    }
    w = Max(w, (m.itemW.n ? lw : m.w) + 12);
    if (!LevelTicks(m, rows, n)) w -= 21;   // (9.75: measured's effect menus)
  }
  if (n > 0 && rows[0] == 0) w = Max(w, m.minW);
  else if (!Col.hstyle || !m.itemW.n) {   // (9.75: a classic sub-menu is as wide as its own items, as designed)
    for (int i = 0; i < n; i++) w = Max(w, m.items[rows[i]].len * 7 + 40);
    w = Max(w, m.w);
  }
  if (m.fixedW > 0 && n > 0 && rows[0] == 0) w = m.fixedW;
  // 9.74: a level of step-cell rows is as wide as its longest row; the colour grid's level is the grid's size
  int cellsW = 0;
  bool grid = false;
  for (int i = 0; i < n; i++) {
    const char* t = m.items[rows[i]].c();
    if (t[0] == 4) cellsW = Max(cellsW, ((int)strlen(t) - 1) * 10 + 1 + 28);
    if (t[0] == 5) grid = true;
  }
  if (cellsW) w = cellsW;
  if (grid) w = 8 * kGridPitch - 2 + 16;
  int h = MenuHeight(m, rowsShown, nShown, ih);
  if (x + w > cw - 4) x = cw - 4 - w;
  if (y + h > ch - 4) y = Max(4, ch - 4 - h);
  return Rect(x, y, w, h);
}

// 9.79: a level with more rows than fit in the window shows a part of them (scrolled with the wheel)
static void ClipLevel(Menu& m, int level, int start, int*& rows, int& n, int ih, int ch) {
  if (m.scrollOf[level] != start) { m.scrollOf[level] = start; m.scrollL[level] = 0; }   // (another sub-menu: from its top)
  int maxVis = Max(4, (ch - 16) / Max(1, ih));
  if (n <= maxVis) { m.scrollL[level] = 0; m.scrollMax[level] = 0; return; }
  m.scrollMax[level] = n - maxVis;
  m.scrollL[level] = Clamp(m.scrollL[level], 0, m.scrollMax[level]);
  rows += m.scrollL[level];
  n = maxVis;
}
// 9.74 (as designed): a sub-menu opens to the right of its menu, or to the left when there is no room
static Rect SubMenuRect(const Menu& m, Rect mr, const int* rows, int n, int ih, int cw, int ch, int subY, int level = 1) {
  Rect r = MenuRect(m, mr.r() - 3, subY, rows, n, ih, cw, ch, level);
  if (r.x < mr.r() - 3 && mr.x - r.w + 3 >= 4) r.x = mr.x - r.w + 3;
  return r;
}
// 9.76: a sub-menu's own sub-menu; flipped to the left it goes left of the top menu too, so it never covers it
static Rect Sub2MenuRect(const Menu& m, Rect mr, Rect sm, const int* rows, int n, int ih, int cw, int ch, int subY) {
  Rect r = SubMenuRect(m, sm, rows, n, ih, cw, ch, subY, 2);
  if (sm.x < mr.x) {   // 9.81 (check): the sub-menu went left of the top menu - its own keeps going left (it opened over
    // the top menu, whose rows took the mouse first: its rows there couldn't be reached)
    if (sm.x - r.w + 3 >= 4) r.x = sm.x - r.w + 3;
    else if (mr.r() - 3 + r.w <= cw) r.x = mr.r() - 3;   // (no room on the left: right of the top menu)
  } else if (r.x < sm.x && r.r() > mr.x && Min(mr.x, sm.x) - r.w + 3 >= 4) r.x = Min(mr.x, sm.x) - r.w + 3;
  return r;
}

void Ui::begin(Canvas* c, Input* i) {
  cv = c;
  in = i;
  lastHitOk = false;
  hitClip = Rect(0, 0, -1, -1);   // 10.0: (a part of the window set for one section only never outlives the frame)
  now = NowSeconds();
  // (after a rest the frames are far apart: a glide starting then takes one ordinary frame's step, not a jump)
  frameDt = prevNow > 0 ? (float)Clamp(now - prevNow, 0.0, animating ? 0.05 : 1.0 / 60) : 0.f;
  prevNow = now;
  frameNo++;
  hot = 0;
  blocked = false;
  menuClickOutside();
}

extern float gAnimSlow;
// 9.77: a value shown easing towards where it is (exponentially, tau seconds); anything not drawn last frame starts where it is
// 9.81: looked up in a hashed table (a short run of slots from the key's own; the stalest one of them is reused)
float Ui::glide(u32 key, float target, float tau) {
  tau *= gAnimSlow;
  if (!smooth || !key) return target;
  Glide* g = nullptr;
  Glide* old = nullptr;
  u32 h0 = (key ^ (key >> 15)) * 0x2C1B3C6Du;
  for (int k = 0; k < 16; k++) {
    Glide& x = glides[(h0 + (u32)k) & (kGlides - 1)];
    if (x.key == key) { g = &x; break; }
    if (!old || x.frame < old->frame) old = &x;
  }
  if (!g) {
    g = old;
    g->key = key;
    g->v = target;
    g->frame = frameNo;
    return target;
  }
  if (g->frame + 1 < frameNo) g->v = target;
  else if (g->frame != frameNo) g->v += (target - g->v) * (1.f - expf(-frameDt / Max(tau, 0.001f)));
  g->frame = frameNo;
  if (fabsf(target - g->v) < 0.0015f) g->v = target;
  else glideMoving = true;
  return g->v;
}

// 9.81: pixels kept from what is drawn (a pop-up fading in or out)
void PixSnap::grab(Canvas* cv, Rect lr) {
  pr = cv->toPhys(lr);
  int x0 = Max(0, pr.x), y0 = Max(0, pr.y), x1 = Min(cv->w, pr.r()), y1 = Min(cv->h, pr.b());
  pr = Rect(x0, y0, Max(0, x1 - x0), Max(0, y1 - y0));
  px.clear();
  if (!px.reserve(Max(1, pr.w * pr.h))) { pr = Rect(x0, y0, 0, 0); return; }   // (10.75: no memory - nothing kept)
  for (int y = 0; y < pr.h; y++) memcpy(px.d + y * pr.w, cv->px + (pr.y + y) * cv->w + pr.x, sizeof(u32) * pr.w);
  px.n = pr.w * pr.h;
}
bool PixSnap::grabPhys(const u32* src, int sw, int sh, Rect phys) {
  px.clear();
  int x0 = Max(0, phys.x), y0 = Max(0, phys.y), x1 = Min(sw, phys.r()), y1 = Min(sh, phys.b());
  pr = Rect(x0, y0, Max(0, x1 - x0), Max(0, y1 - y0));
  if (!src || pr.w <= 0 || pr.h <= 0) return false;
  for (int k = 0; k < 16; k++) {   // (a picture wiped for a full redraw is all 0xFFFFFFFF; drawn pixels never are)
    u32 v = src[(pr.y + pr.h * k / 16) * sw + pr.x + pr.w * ((k * 7) % 16) / 16];
    if ((v >> 24) == 0xFF) return false;
  }
  if (!px.reserve(pr.w * pr.h)) return false;   // (10.75: no memory)
  for (int y = 0; y < pr.h; y++) memcpy(px.d + y * pr.w, src + (pr.y + y) * sw + pr.x, sizeof(u32) * pr.w);
  px.n = pr.w * pr.h;
  return true;
}
void PixSnap::mix(Canvas* cv, float keepNew) const {
  if (px.n != pr.w * pr.h || pr.r() > cv->w || pr.b() > cv->h) return;
  int ai = Clamp((int)(keepNew * 256), 0, 256), bi = 256 - ai;
  if (ai >= 256) return;
  for (int y = 0; y < pr.h; y++) {
    u32* d = cv->px + (pr.y + y) * cv->w + pr.x;
    const u32* o = px.d + y * pr.w;
    for (int x = 0; x < pr.w; x++) {
      u32 a = d[x], b = o[x];
      d[x] = (((((a >> 16) & 255) * ai + ((b >> 16) & 255) * bi) >> 8) << 16) | (((((a >> 8) & 255) * ai + ((b >> 8) & 255) * bi) >> 8) << 8) |
             (((a & 255) * ai + (b & 255) * bi) >> 8);
    }
  }
}

// 9.81: pop-ups fade in as they appear and out as they go (one animation for all of Heist: Anim::PopIn / PopOut)
void Ui::popBegin(u32 id, Rect r, bool fade, bool quick) {
  if (popN >= 4) { popOver++; return; }   // (nested too deep: drawn as it is; its popEnd matches this)
  int slot = -1;
  for (int k = 0; k < kPops; k++)   // the same pop-up drawn last frame (or already this frame)
    if (pops[k].id == id && pops[k].closeT0 < 0 && pops[k].frame + 1 >= frameNo) { slot = k; break; }
  if (slot < 0) {   // a new one: a free slot (or the stalest)
    for (int k = 0; k < kPops; k++) {
      const Pop& q = pops[k];
      bool free = q.id == 0 || (q.closeT0 < 0 && q.frame + 1 < frameNo);
      if (free) { slot = k; break; }
      if (slot < 0 || q.frame < pops[slot].frame) slot = k;
    }
    pops[slot].id = id;
    pops[slot].closeT0 = -1;
    pops[slot].t0 = fade ? now : now - 10.0;
  }
  pops[slot].inS = quick ? Anim::MenuIn : Anim::PopIn;
  pops[slot].outS = quick ? Anim::MenuOut : Anim::PopOut;
  if (!fade) pops[slot].t0 = Min(pops[slot].t0, now - 10.0);
  pops[slot].frame = frameNo;
  PopOpen& o = popStk[popN++];
  o.slot = slot;
  o.r = r;
  o.t = (float)((now - pops[slot].t0) / (pops[slot].inS * gAnimSlow));
  if (o.t < 1.f) o.under.grab(cv, r);
}
void Ui::popEnd() {
  if (popOver > 0) { popOver--; return; }
  if (popN <= 0) return;
  PopOpen& o = popStk[--popN];
  if (o.t < 1.f) { o.under.mix(cv, Smooth01(o.t)); glideMoving = true; }
  Pop& q = pops[o.slot];
  q.fromPrev = o.r.w * o.r.h * 4 >= cv->lw * cv->lh;   // 9.81 (check): a big one is taken from the last frame when it goes
  if (q.fromPrev) { q.lastPR = cv->toPhys(o.r); q.last.px.clear(); }
  else q.last.grab(cv, o.r);   // (how it looks now: what fades out if it goes)
}
void Ui::popFadeOuts() {
  for (int k = 0; k < kPops; k++) {
    Pop& q = pops[k];
    if (!q.id) continue;
    if (q.closeT0 < 0 && q.frame + 1 == frameNo) {   // drawn last frame, not this one: gone
      q.closeT0 = now;
      if (q.fromPrev && !q.last.grabPhys(cv->prev, cv->w, cv->h, q.lastPR)) { q.id = 0; q.closeT0 = -1; continue; }
    }
    if (q.closeT0 < 0) continue;
    float t = (float)((now - q.closeT0) / (q.outS * gAnimSlow));
    if (t >= 1.f) { q.id = 0; q.closeT0 = -1; q.last.px.clear(); continue; }
    q.last.mix(cv, Smooth01(t));
    glideMoving = true;
  }
}
bool Ui::popFading() const {
  for (int k = 0; k < kPops; k++)
    if (pops[k].id && (pops[k].closeT0 >= 0 || (pops[k].frame == frameNo && now - pops[k].t0 < pops[k].inS * gAnimSlow))) return true;
  return false;
}
// 9.81: a drag's new position (0..1) - see dragStart
// (step by step: each move counts at the speed of its moment - SHIFT pressed or let go mid-drag changes the speed from
// there on and nothing jumps or is lost; held against an end, turning back answers at once)
float Ui::dragN(float cur, float c, float travel, bool vertical, bool exact) {
  (void)cur;
  dragShift = in->shift;
  float px = (exact ? Max(24.f, travel) : Max(Anim::DragPx, travel)) * (in->shift ? Anim::FineX : 1.f);   // (exact still keeps a floor, so a slider squeezed to nothing is not swept by one pixel)
  float d = vertical ? dragY0 - c : c - dragY0;   // since the last move
  dragY0 = c;
  dragV0 = Clamp(dragV0 + d / px, 0.f, 1.f);
  return dragV0;
}

// a click outside an open menu closes it and is swallowed (also called again once a dialog has handed the input back)
void Ui::menuClickOutside() {
  // (10.37, measured: an open menu or drop-down takes no keys - Esc goes on to the host)
  if (menu.open) {
    int ih = MenuRowH(menu);
    int rows0[kMenuRowsMax], n = MenuLevel(menu, 0, rows0, kMenuRowsMax), *rows = rows0;
    ClipLevel(menu, 0, 0, rows, n, ih, cv->lh);
    Rect mr = MenuRect(menu, menu.x, menu.y, rows, n, ih, cv->lw, cv->lh, 0);
    bool inside = mr.contains(in->mx, in->my);
    if (menu.sub >= 0) {
      int sr0[kMenuRowsMax], sn = MenuLevel(menu, menu.sub + 1, sr0, kMenuRowsMax), *sr = sr0;
      ClipLevel(menu, 1, menu.sub + 1, sr, sn, ih, cv->lh);
      Rect sm = SubMenuRect(menu, mr, sr, sn, ih, cv->lw, cv->lh, menu.subY);
      inside |= sm.contains(in->mx, in->my);
      if (menu.sub2 >= 0) {   // 9.76: a sub-menu's own sub-menu (the chain menu's folders in folders)
        int s20[kMenuRowsMax], n2 = MenuLevel(menu, menu.sub2 + 1, s20, kMenuRowsMax), *s2 = s20;
        ClipLevel(menu, 2, menu.sub2 + 1, s2, n2, ih, cv->lh);
        inside |= Sub2MenuRect(menu, mr, sm, s2, n2, ih, cv->lw, cv->lh, menu.sub2Y).contains(in->mx, in->my);
      }
    }
    // the menu gets the mouse first
    blocked = true;
    if (menu.sliderDrag && !in->down[0] && !in->released[0]) menu.sliderDrag = false;   // kept through the release frame
    if (menu.sliderDrag) inside = true;
    if ((in->pressed[0] || in->pressed[1]) && !inside) {
      menu.open = false;   // click outside: close and swallow the click
      in->pressed[0] = in->pressed[1] = false;
    }
    // 11.12: Esc closes the open menu (and is used up - the panel or the host behind it does not get it too)
    int nk = 0;
    for (int k = 0; k < in->nkeys; k++)
      if (in->keys[k] == KEY_ESC) menu.open = false; else in->keys[nk++] = in->keys[k];
    in->nkeys = nk;
  }
}

extern float gAnimSlow;
static void DrawMenuRows(Ui& ui, Canvas* cv, Input* in, Menu& menu, Rect mr, const int* rows, int n, int ih, int level) {
  const bool top = level == 0;
  bool pendSeen = false;   // 9.81: a sub-menu row of this level is pointed at
  const bool noTicks = Col.hstyle && !LevelTicks(menu, rows, n);
  if (Col.hstyle) {   // classic: square panel, dark edge, soft shadow down-right
    for (int k = 4; k >= 1; k--) cv->fill(Rect(mr.x + k, mr.y + k, mr.w, mr.h), WithA(0xFF000000, 18 + 10 * (4 - k)));
    cv->fill(mr, Col.menuBg);
    cv->frame(mr, Col.synthwave ? Col.menuEdge : StyleFixed(0xFF4D4D4D, 0xFF676E72));   // (9.75: a darker edge, as designed)
    if (Col.decor == DECOR_ARCADE) ArcadePop(*cv, mr);
    if (Col.decor == DECOR_BRICKS) BricksPop(*cv, mr);
    if (Col.decor == DECOR_HEAT) HeatPop(*cv, mr);
  } else {
    cv->rrect(mr.x + 1.f, mr.y + 3.f, (float)mr.w, (float)mr.h, 6, 0x66000000);   // shadow
    cv->rrect(mr, 5, Col.menuBg);
    cv->rrectStroke(mr, 5, 1, Col.menuEdge);
  }
  if (level >= 0 && level < 3 && menu.scrollMax[level] > 0) {   // 9.79: a scrolled level: the wheel moves it; a bar at its right
    if (mr.contains(in->mx, in->my) && in->wheel != 0) {
      menu.scrollL[level] = Clamp(menu.scrollL[level] - (in->scrollY() > 0 ? 3 : -3), 0, menu.scrollMax[level]);
      in->wheel = 0;
      if (level == 0) menu.sub = menu.sub2 = -1;
      else if (level == 1) menu.sub2 = -1;
    }
  }
  int y = mr.y + (Col.hstyle ? 4 : 3);
  for (int i = 0; i < n; i++) {
    int k = rows[i];
    const char* t = menu.items[k].c();
    if (!strcmp(t, "-")) {
      if (Col.hstyle) { cv->hline(mr.x + 8, mr.r() - 8, y + 10, Col.decor ? Col.raised : StyleFixed(0xFF4D4D4D, 0xFF676E72)); y += 20; }   // (9.74: a whole row, as designed; 10.12: the border's colour)
      else { cv->hline(mr.x + 8, mr.r() - 8, y + 3, Col.menuEdge); y += 7; }
      continue;
    }
    if (!strcmp(t, "=")) {   // a tall separator (the classic pad bank menu)
      cv->hline(mr.x + 6, mr.r() - 4, y + 10, Col.synthwave ? Col.menuEdge : Col.hstyle ? 0xFF262626 : Col.menuEdge);
      y += 20;
      continue;
    }
    if (t[0] == 5) {   // 9.74: the colour-label grid (cell 0: none - a red cross)
      int gx = mr.x + 8, gy = y + 4, hov = -1;
      for (int c = 0; c < 64; c++) {
        Rect cr(gx + c % 8 * kGridPitch, gy + c / 8 * kGridPitch, 12, 12);
        bool hc = Rect(cr.x - 1, cr.y - 1, kGridPitch, kGridPitch).contains(in->mx, in->my);
        if (hc) hov = c;
        cv->frame(cr, hc ? Col.accent : 0xFF000000);
        if (c == 0) {
          cv->fill(Rect(cr.x + 1, cr.y + 1, 10, 10), StyleFixed(0xFFFFFFFF, 0xFFFFFFFF));
          cv->line(cr.x + 2.f, cr.y + 2.f, cr.x + 10.f, cr.y + 10.f, 1.5f, StyleFixed(0xFFDC1616, 0xFFDC1616));
          cv->line(cr.x + 10.f, cr.y + 2.f, cr.x + 2.f, cr.y + 10.f, 1.5f, StyleFixed(0xFFDC1616, 0xFFDC1616));
        } else cv->fill(Rect(cr.x + 1, cr.y + 1, 10, 10), StyleFixed(gMenuColours[c], gMenuColours[c]));
        if (c == menu.gridMark) cv->frame(Rect(cr.x - 1, cr.y - 1, 14, 14), Col.accent);
      }
      if (!menu.armed) {
        bool moved = abs(in->mx - menu.openMx) > 8 || abs(in->my - menu.openMy) > 8;
        if ((in->pressed[0] && ui.frameNo != menu.openFrame) || (!in->down[0] && !in->released[0]) || (in->down[0] && moved && ui.now - menu.openT > 0.25)) menu.armed = true;
      }
      if (hov >= 0 && in->released[0] && menu.armed) {
        menu.result = k;
        menu.gridPick = hov;
        menu.resultOwner = menu.owner;
        menu.open = false;
      }
      y += kGridH;
      continue;
    }
    if (!strcmp(t, "~")) {   // a slider row: drag anywhere on it
      Rect row(mr.x + 3, y, mr.w - 6, ih);
      float x0 = mr.x + 31.f, x1 = mr.x + 138.f;   // the knob's travel
      // 9.81 (the DAW model, as every slider): a drag moves it from where it was - no jump to the mouse
      if (in->pressed[0] && row.contains(in->mx, in->my)) { menu.sliderDrag = true; ui.dragY0 = (float)in->mx; ui.dragV0 = menu.slider; ui.dragShift = in->shift; }
      if (menu.sliderDrag) {
        if (in->down[0]) {
          float nv = ui.dragN(menu.slider, (float)in->mx, x1 - x0, false);
          if (nv != menu.slider) { menu.slider = nv; menu.sliderMoved = true; }
        }
      }
      if (in->wheel != 0 && row.contains(in->mx, in->my)) { menu.slider = Clamp(menu.slider + in->wheel * 0.02f, 0.f, 1.f); menu.sliderMoved = true; }
      float cy = y + 9.5f, kx = x0 + (x1 - x0) * menu.slider;
      int tr = (int)kx - 11;   // the track runs up to the knob, 3 px short of it
      if (Col.decor == DECOR_HEAT) { cv->fill(Rect(mr.x + 24, y + 7, (int)x1 + 8 - (mr.x + 24), 6), 0xFF2E2E32); if (tr > mr.x + 24) cv->fill(Rect(mr.x + 24, y + 7, tr - (mr.x + 24), 6), 0xFFD2281E); cv->circle(kx + 0.5f, cy, 7.5f, 0xFFF2EFEB); cv->circle(kx + 0.5f, cy, 3.f, 0xFF0B0B0C); } else {   // (Heat: a steel groove, ember up to a bone-white knob - it was black on black)
      if (tr > mr.x + 24) cv->fill(Rect(mr.x + 24, y + 6, tr - (mr.x + 24), 8), Col.hstyle ? Col.meterBg : Col.accent);
      cv->circle(kx + 0.5f, cy, 7.5f, Col.hstyle && !Col.decorDark ? Col.bg : Col.text); }   // (10.21, Bricks Dark: a light knob on the slate)
      y += ih;
      continue;
    }
    bool sub = t[0] == '>';
    if (sub) t++;
    bool disabled = t[0] == '!';
    if (disabled) t++;
    bool ticked = t[0] == 2;
    if (ticked) t++;
    bool marked = t[0] == 3;   // 9.24: highlighted (a graph that has data)
    if (marked) t++;
    Rect ir(mr.x + 3, y, mr.w - 6, ih);
    bool h = ir.contains(in->mx, in->my) && !disabled;
    // 9.81 (as a modern DAW's): a sub-menu opens once its row has been pointed at for Anim::SubDelay (at once on a click); the
    // row lights at once
    if (sub && h && level <= 1) {
      pendSeen = true;
      int& cur = top ? menu.sub : menu.sub2;
      if (cur != k) {
        if (menu.pend[level] != k) { menu.pend[level] = k; menu.pendT[level] = ui.now; }
        if (in->pressed[0] || ui.now - menu.pendT[level] >= Anim::SubDelay * gAnimSlow) {
          if (top) { if (menu.sub != k) menu.sub2 = -1; menu.sub = k; menu.subY = y - (Col.hstyle ? 4 : 3); }   // (9.75: its first row level with this one, as designed)
          else { menu.sub2 = k; menu.sub2Y = y - (Col.hstyle ? 4 : 3); }   // 9.76: one level further
          menu.pend[level] = -1;
        }
        ui.animating = true;   // (the next frame soon: it opens on time, and once open it is drawn - and unfolds - at once)
      } else menu.pend[level] = -1;
    }
    bool open = sub && (menu.sub == k || menu.sub2 == k);
    int icon = -1;
    if (t[0] == 1 && t[1]) { icon = t[1] - 'A'; t += 2; }
    if (marked && !(h || open) && !Col.hstyle) cv->fill(Rect(ir.x, ir.y + 1, ir.w, ir.h - 2), WithA(Col.accent, 0x60));
    if (marked && Col.hstyle) {   // 9.53 (as designed): a small black square before the name
      float cy = ir.y + ih * 0.5f;
      cv->fill(Rect(ir.x + 9, (int)cy - 3, 6, 6), Col.decor == DECOR_HEAT ? 0xFFFF8A1F : Col.decorDark ? Col.text : 0xFF000000);   // (Heat: an ember - this graph holds data; Bricks Dark: light)
    }
    if (Col.hstyle) {
      if (h || open) cv->fill(Rect(ir.x, ir.y, ir.w, ir.h), Col.accent);
    } else if (h || open) cv->rrect(ir, 3, Col.accent);
    u32 tc = Col.studio ? (disabled ? Col.textFaint : h || open ? Col.accentText : Col.caption) : Col.synthwave ? (disabled ? Col.textFaint : h || open ? Col.accentText : Col.text) : Col.hstyle ? (disabled ? StyleFixed(0xFF737373, 0xFF767879) : Col.accentText) : ((h || open) ? Col.accentText : (disabled ? Col.textFaint : Col.text));
    if (Col.decorDark) tc = (h || open) && !disabled ? Col.accentText : disabled ? Col.textFaint : Col.text;   // (10.21, Bricks Dark: light names on the slate menu, dark on the lit row)
    int tx = Col.hstyle ? (noTicks ? 4 : 25) : 9;
    if (icon >= 0 && gMenuIcon) { gMenuIcon(cv, icon, Rect(ir.x + 3, ir.y + 2, 30, ir.h - 4), tc); tx = 37; }   // (9.74: as designed)
    if (k == menu.checked || ticked) {   // the current choice: a tick
      float cx = ir.x + 9.f, cy = ir.y + ih * 0.5f;
      float tw = Col.hstyle ? 3.f : 2.f;
      u32 kc = (Col.synthwave || Col.studio) ? tc : Col.hstyle && !disabled && Col.decor != DECOR_HEAT && !Col.decorDark ? 0xFF000000 : tc;   // (10.21: Bricks Dark - the tick in the row's own ink)
      cv->line(cx, cy, cx + 3, cy + 3, tw, kc);
      cv->line(cx + 3, cy + 3, cx + 9, cy - 4, tw, kc);
    }
    if (t[0] == 4) {   // 9.74 (as designed): a row of step cells, X filled
      int cx0 = mr.x + 7, cy0 = ir.y + ih / 2 - 4;
      u32 ec = (h || open) && !Col.hstyle ? tc : Col.decorDark ? Col.textDim : StyleFixed(0xFF646464, 0xFF646464);
      int nc = (int)strlen(t + 1);
      for (int c = 0; c < nc; c++) {
        Rect cr(cx0 + c * 10, cy0, 11, 8);
        cv->frame(cr, ec);
        if (t[1 + c] == 'X') cv->fill(Rect(cr.x + 2, cr.y + 2, 7, 4), ec);
      }
    } else {
      gTextDim = disabled;   // (10.23: a greyed row stays greyed under the readability guard)
      cv->textBox(FONT_NORMAL, Rect(ir.x + tx, ir.y, ir.w - tx - 5, ir.h), t, tc);
      gTextDim = 0;
    }
    if (sub && Col.hstyle) {   // classic: a large solid arrow at the right edge
      // (9.75, as designed: 11 x 12, grey - black on the row pointed at or open)
      float tx2 = (float)mr.r() - 2.5f, cy = ir.y + 10.f;
      cv->tri(tx2 - 10.5f, cy - 6.f, tx2 - 10.5f, cy + 6.f, tx2, cy,
              (Col.synthwave || Col.studio) ? tc : disabled ? (Col.decor ? StyleFixed(0xFF737373, 0xFF767879) : StyleFixed(0xFF858687, 0xFFAAAFB2))   // (9.98: a greyed row's
                       : (h || open) ? (Col.decorDark ? Col.accentText : 0xFF000000) : Col.decorDark ? Col.textDim : StyleFixed(0xFF4D4D4E, 0xFF676E72));   //  arrow lighter than its text, as designed; Bricks Dark: light on the slate)
    } else if (sub) {
      float cx = (float)ir.r() - 10, cy = ir.y + ih * 0.5f;
      cv->tri(cx - 3, cy - 4, cx - 3, cy + 4, cx + 2, cy, tc);
    }
    if (h && !sub && top && menu.sub >= 0) { menu.sub = -1; menu.sub2 = -1; }   // pointing at a plain item of the top level closes the sub-menu
    if (h && !sub && level == 1 && menu.sub2 >= 0) menu.sub2 = -1;
    if (!menu.armed) {   // 9.48: a click opens it and a second click picks; press, hold and drag: the release picks (once held a moment)
      bool moved = abs(in->mx - menu.openMx) > 8 || abs(in->my - menu.openMy) > 8;
      if ((in->pressed[0] && ui.frameNo != menu.openFrame) || (!in->down[0] && !in->released[0]) || (in->down[0] && moved && ui.now - menu.openT > 0.25)) menu.armed = true;
    }
    if (h && !sub && in->released[0] && !menu.sliderDrag && menu.armed) {
      menu.result = k;
      menu.resultOwner = menu.owner;
      menu.open = false;
    }
    y += ih;
  }
  if (!pendSeen && level <= 1) menu.pend[level] = -1;   // 9.81: pointed away before it opened
  if (level >= 0 && level < 3 && menu.scrollMax[level] > 0) {   // 9.79: the scrolled level's bar
    int tot = n + menu.scrollMax[level], th = Max(16, (mr.h - 8) * n / Max(1, tot));
    int ty = mr.y + 4 + (mr.h - 8 - th) * menu.scrollL[level] / Max(1, menu.scrollMax[level]);
    cv->fill(Rect(mr.r() - 6, mr.y + 4, 4, mr.h - 8), WithA(Col.raised, 0x60));
    cv->fill(Rect(mr.r() - 6, ty, 4, th), Col.raised);
  }
  (void)ui;
}

float gAnimSlow = 1.f;   // test aid (HEIST_ANIMSLOW): slows the UI animations down to look at them

// 9.77: a smooth menu that has just closed fades out over what is drawn now (the whole window is drawn every frame, so
// nothing of it is left behind once it has gone)
void Ui::menuFadeOut() {
  if (closeT0 < 0) return;
  const double kOut = Anim::MenuOut * gAnimSlow;   // 9.81: the one animation (10.0: menus 25 % quicker)
  double t = (NowSeconds() - closeT0) / kOut;
  if (t >= 1.0 || nClose <= 0) { closeT0 = -1; nClose = 0; return; }
  float e = (float)t;
  int ai = Clamp((int)((1.f - e * e * (3.f - 2.f * e)) * 256), 0, 256), bi = 256 - ai;
  for (int k = 0; k < nClose; k++) {
    Rect pr = closeR[k];
    if (pr.x < 0 || pr.y < 0 || pr.x + pr.w > cv->w || pr.y + pr.h > cv->h || closePx[k].n != pr.w * pr.h) continue;
    for (int y = 0; y < pr.h; y++)
      for (int x = 0; x < pr.w; x++) {
        bool done = false;   // (where the levels overlap, the first one's picture has it already: blended once)
        for (int j = 0; j < k && !done; j++) done = closeR[j].contains(pr.x + x, pr.y + y);
        if (done) continue;
        u32& d = cv->px[(pr.y + y) * cv->w + pr.x + x];
        u32 o = closePx[k][y * pr.w + x];
        u32 r = (((o >> 16) & 255) * ai + ((d >> 16) & 255) * bi) >> 8, g = (((o >> 8) & 255) * ai + ((d >> 8) & 255) * bi) >> 8,
            b = ((o & 255) * ai + (d & 255) * bi) >> 8;
        d = (r << 16) | (g << 8) | b;
      }
  }
  animating = true;
}

void Ui::end() {
  // 9.50 (as designed): menus close at once - no unfold, no closing fade (a slow frame left a ghost of the menu behind);
  // 9.72: they fade in quickly as they open (below). 9.77: on the pattern page they unfold as they open and fade out as
  // they close
  animating = glideMoving;
  glideMoving = false;
  if (!menu.open) {
    if (wasOpen && closeSmooth && nClose > 0) closeT0 = NowSeconds();
    wasOpen = false;
    closeSmooth = false;
    menuFadeOut();
    return;
  }
  closeT0 = -1;
  wasOpen = true;
  int ih = MenuRowH(menu);
  int rows0[kMenuRowsMax], n = MenuLevel(menu, 0, rows0, kMenuRowsMax), *rows = rows0;
  ClipLevel(menu, 0, 0, rows, n, ih, cv->lh);
  Rect mr = MenuRect(menu, menu.x, menu.y, rows, n, ih, cv->lw, cv->lh, 0);
  menu.x = mr.x;
  menu.y = mr.y;
  // (9.81: the sub-menus are laid out once the level over them has been drawn - one that opens this frame shows this
  //   frame, and one closed this frame is gone this frame)
  Rect sm;
  int sr0[kMenuRowsMax], sn = 0, *sr = sr0;
  auto laySub = [&]() {
    sn = 0;
    if (menu.sub < 0) return;
    sn = MenuLevel(menu, menu.sub + 1, sr0, kMenuRowsMax);
    sr = sr0;
    ClipLevel(menu, 1, menu.sub + 1, sr, sn, ih, cv->lh);
    sm = SubMenuRect(menu, mr, sr, sn, ih, cv->lw, cv->lh, menu.subY);
  };
  Rect sm2;
  int s20[kMenuRowsMax], n2 = 0, *s2 = s20;
  auto laySub2 = [&]() {
    n2 = 0;
    if (menu.sub < 0 || menu.sub2 < 0) return;
    n2 = MenuLevel(menu, menu.sub2 + 1, s20, kMenuRowsMax);
    s2 = s20;
    ClipLevel(menu, 2, menu.sub2 + 1, s2, n2, ih, cv->lh);
    sm2 = Sub2MenuRect(menu, mr, sm, s2, n2, ih, cv->lw, cv->lh, menu.sub2Y);
  };
  // 9.72: a short fade as a menu (or its sub-menu) opens - about 90 ms; closing stays instant (no ghost left behind)
  // 9.77: a smooth one (the pattern page's) unfolds downwards as it fades in (sub-menus sideways), a little slower
  // 9.81: one animation for all of Heist - every menu, drop-down and sub-menu unfolds and fades in over Anim::MenuIn and
  // fades out over Anim::MenuOut, on every page (10.0: 25 % quicker than the other pop-ups)
  const bool smo = menu.smooth;
  const double kFade = Anim::MenuIn * gAnimSlow, kSubFade = Anim::MenuIn * gAnimSlow;   // (10.0: 25 % quicker)
  double age = NowSeconds() - menu.t0;
  auto grab = [&](Rect lr, Vec<u32>& keep, Rect& pr) {
    PixSnap sn;
    sn.grab(cv, Rect(lr.x - 2, lr.y - 2, lr.w + 8, lr.h + 8));
    pr = sn.pr;
    keep.clear();
    bool room = keep.reserve(Max(1, Max(pr.w * pr.h, sn.px.n)));   // (10.75: no memory - nothing kept)
    if (room && sn.px.n) memcpy(keep.d, sn.px.d, sizeof(u32) * sn.px.n);
    keep.n = room ? sn.px.n : 0;
    if (!room) pr = Rect(pr.x, pr.y, 0, 0);   // (nothing kept: nothing to blend or unfold)
  };
  auto blend = [&](const Vec<u32>& keep, Rect pr, float a) {   // what was under it, faded towards the menu
    int ai = Clamp((int)(a * 256), 0, 256), bi = 256 - ai;
    for (int y = 0; y < pr.h; y++)
      for (int x = 0; x < pr.w; x++) {
        u32& d = cv->px[(pr.y + y) * cv->w + pr.x + x];
        u32 o = keep[y * pr.w + x];
        u32 r = (((d >> 16) & 255) * ai + ((o >> 16) & 255) * bi) >> 8, g = (((d >> 8) & 255) * ai + ((o >> 8) & 255) * bi) >> 8,
            b = ((d & 255) * ai + (o & 255) * bi) >> 8;
        d = (r << 16) | (g << 8) | b;
      }
  };
  // 9.77: the smooth unfold - the part shown so far (with a soft edge) fades in; the rest is still what was under it
  auto unfold = [&](const Vec<u32>& keep, Rect pr, float t, bool across) {
    // (eases out: quick at first, settling; 9.81: over the whole fade-in - before, it looked done in 60 % of it)
    float e = 1.f - (1.f - t) * (1.f - t);
    float fa = Smooth01(t * 1.2f);
    float len = (float)(across ? pr.w : pr.h), edge = len * e, soft = 8.f * cv->sc;
    for (int y = 0; y < pr.h; y++)
      for (int x = 0; x < pr.w; x++) {
        float at = (float)(across ? x : y);
        float a = fa * Clamp((edge - at) / soft + 1.f, 0.f, 1.f);
        int ai = Clamp((int)(a * 256), 0, 256), bi = 256 - ai;
        u32& d = cv->px[(pr.y + y) * cv->w + pr.x + x];
        u32 o = keep[y * pr.w + x];
        u32 r = (((d >> 16) & 255) * ai + ((o >> 16) & 255) * bi) >> 8, g = (((d >> 8) & 255) * ai + ((o >> 8) & 255) * bi) >> 8,
            b = ((d & 255) * ai + (o & 255) * bi) >> 8;
        d = (r << 16) | (g << 8) | b;
      }
  };
  bool fadeMain = age < kFade;
  Vec<u32> keepM, keepS;
  Rect prM, prS;
  if (fadeMain) grab(mr, keepM, prM);
  DrawMenuRows(*this, cv, in, menu, mr, rows, n, ih, 0);
  if (fadeMain) {
    float t = (float)(age / kFade);
    if (smo) unfold(keepM, prM, t, false);
    else blend(keepM, prM, t * t * (3 - 2 * t));
    animating = true;
  }
  laySub();
  // (it starts unfolding one frame back: its first frame already shows - a fade from nothing shows nothing at first)
  if (menu.sub != fadeSub) { fadeSub = menu.sub; subT0 = NowSeconds() - frameDt; }
  if (menu.sub < 0) fadeSub2 = -1;
  double subAge = NowSeconds() - subT0;
  bool fadeSubOn = menu.sub >= 0 && subAge < kSubFade;
  if (menu.open && menu.sub >= 0) {
    if (fadeSubOn) grab(sm, keepS, prS);
    DrawMenuRows(*this, cv, in, menu, sm, sr, sn, ih, 1);
    if (fadeSubOn) {
      float t = (float)(subAge / kSubFade);
      if (smo) unfold(keepS, prS, t, true);
      else blend(keepS, prS, t * t * (3 - 2 * t));
      animating = true;
    }
    laySub2();
    if (menu.sub2 != fadeSub2) { fadeSub2 = menu.sub2; sub2T0 = NowSeconds() - frameDt; }
    double sub2Age = NowSeconds() - sub2T0;
    if (menu.open && menu.sub2 >= 0 && n2 > 0) {   // 9.81: it unfolds too
      bool f2 = sub2Age < kSubFade;
      Vec<u32> keep2;
      Rect pr2;
      if (f2) grab(sm2, keep2, pr2);
      DrawMenuRows(*this, cv, in, menu, sm2, s2, n2, ih, 2);
      if (f2) {
        float t = (float)(sub2Age / kSubFade);
        if (smo) unfold(keep2, pr2, t, true);
        else blend(keep2, pr2, t * t * (3 - 2 * t));
        animating = true;
      }
    }
  }
  // 9.77: what a smooth menu looks like now: if it closes, it fades out from this
  if (menu.open && smo) {
    Rect lv[3] = {mr, menu.sub >= 0 ? sm : Rect(), menu.sub >= 0 && menu.sub2 >= 0 && n2 > 0 ? sm2 : Rect()};
    nClose = 0;
    for (int k = 0; k < 3; k++) {
      if (lv[k].w <= 0 || lv[k].h <= 0) continue;
      Rect pr;
      grab(lv[k], closePx[nClose], pr);
      closeR[nClose++] = pr;
    }
    closeSmooth = true;
  } else if (menu.open) {
    nClose = 0;
    closeSmooth = false;
  }
  if (!menu.open) {   // picked this frame (a smooth one fades out from how it looked last frame)
    if (closeSmooth && nClose > 0) { closeT0 = NowSeconds(); menuFadeOut(); }
    wasOpen = false;
    closeSmooth = false;
  }
}

void Ui::openMenu(u32 owner, int x, int y, const char* const* items, int n, int tag) {
  struct SiBack { Canvas* c; int si; ~SiBack() { if (c) c->si = si; } } siBack{cv, cv ? cv->si : 0};   // 11.27: measured in the UI's own text
  if (cv && cv->siUi >= 0) cv->si = cv->siUi;
  menu.open = true;
  menu.owner = owner;
  menu.tag = tag;
  menu.x = x + ox;
  menu.y = y + oy;
  menu.items.clear();
  int w = Col.hstyle ? 0 : 120;   // 9.74 (as designed): as wide as its longest item (no minimum)
  menu.itemW.clear();
  for (int i = 0; i < n; i++) {
    menu.items.push(Str(items[i]));
    int iw = 0;
    if (items[i][0] != 4 && items[i][0] != 5) {   // (step-cell rows and the colour grid size their own level)
      const char* tx = items[i] + (Col.hstyle && items[i][0] == '>' ? 1 : 0);
      if (Col.hstyle) {   // 10.12: the greyed mark and the tick marks are not drawn as text - no width for them
        if (tx[0] == '!') tx++;
        if (tx[0] == 2 || tx[0] == 3) tx++;
      }
      iw = (int)cv->textWidth(FONT_NORMAL, tx) + (Col.hstyle ? 28 : 34) + (items[i][0] == 1 ? 12 : 0)   // (a picture: more room)
           + (Col.hstyle && items[i][0] == '>' ? 15 : 0);   // (9.75: a sub-menu's arrow, as designed)
    }
    menu.itemW.push(iw);
    w = Max(w, iw);
  }
  menu.w = w;
  menu.result = -1;
  menu.minW = 0;
  menu.gridPick = menu.gridMark = -1;
  menu.sub = menu.sub2 = -1;
  menu.pend[0] = menu.pend[1] = -1;   // 9.81
  for (int k = 0; k < 3; k++) { menu.scrollL[k] = menu.scrollMax[k] = 0; menu.scrollOf[k] = -1; }   // 9.79
  menu.checked = -1;
  menu.sliderDrag = menu.sliderMoved = false;
  menu.fixedW = 0;
  menu.tickRoom = false;
  menu.smooth = smooth;   // 9.77
  if (!wasOpen) menu.t0 = NowSeconds();   // (a menu replacing an open one appears at once)
  menu.openMx = in->mx;
  menu.openMy = in->my;
  menu.armed = false;
  menu.openFrame = frameNo;
  menu.openT = NowSeconds();
  in->released[0] = false;   // the release of the opening click must not pick an item
}

static void HifiButtonFace(Canvas& cv, Rect r, u32 face, bool on, bool hot, bool pressed) {
  if (r.w < 7 || r.h < 6) return;
  const int radius = Min(3, Min(r.w, r.h) / 4);
  // Keep the shadow inside the control bounds so compact phase buttons do not
  // get clipped by the row below them.
  cv.rrect(Rect(r.x + 1, r.y + 1, Max(1, r.w - 2), Max(1, r.h - 2)), (float)radius, 0x35000000);
  cv.rrect(r, (float)radius, Col.knobTrack);
  Rect top = r.inset(1);
  if (pressed && top.h > 2) top.y++;
  if (top.w > 2 && top.h > 2) cv.metal(top, on ? MixColor(face, Col.accent, .20f) : face);
  cv.rrectStroke(r, (float)radius, 1.f, hot ? Col.lineHi : MixColor(Col.line, Col.knobTrack, .45f));
  if (r.w > 14 && r.h > 8) {
    cv.hline(r.x + 3, r.r() - 3, r.y + 1, MixColor(face, 0xFFFFFFFF, hot ? .50f : .28f));
    cv.hline(r.x + 3, r.r() - 3, r.b() - 1, MixColor(face, Col.knobTrack, .62f));
  }
  if (on) {
    float cx = r.w >= 34 ? r.x + 6.f : r.r() - 4.f;
    float cy = r.h >= 17 ? r.y + r.h * .5f : r.y + 3.5f;
    cv.circle(cx + .5f, cy + 1.f, r.w >= 34 ? 3.2f : 2.2f, 0x55000000);
    cv.circle(cx, cy, r.w >= 34 ? 2.7f : 1.8f, hot ? Col.accentHi : Col.accent);
    cv.circle(cx - .45f, cy - .55f, .8f, 0xFFFFE6B7);
  }
}

bool Ui::button(u32 id, Rect r, const char* label, bool on, int font) {
  bool h = mouseIn(r);
  if (h) hot = id;
  bool fire = false;
  if (h && in->pressed[0]) { active = id; fire = true; }
  if (active == id && in->released[0]) active = 0;
  if (Col.studio) {
    cv->studioKey(r, on ? Col.accent : h ? Col.raisedHi : Col.raised, active == id && in->down[0]);
    cv->textBox(font,r,label,on ? Col.onAccent : Col.btnInk,ALIGN_CENTER);
    return fire;
  }
  if (Col.hifi) {
    bool down = active == id && in->down[0];
    u32 face = on ? MixColor(Col.raised, Col.accent, .30f) : (h ? Col.raisedHi : Col.raised);
    HifiButtonFace(*cv, r, face, on, h, down);
    Rect tx = r;
    if (r.w >= 34 && r.h >= 17) { tx.x += 8; tx.w -= 8; }
    cv->textBox(font, tx, label, on ? Col.inkDark : (h ? Col.inkDark : Col.btnInk), ALIGN_CENTER);
    return fire;
  }
  u32 bg = on ? Col.accent : (h ? Col.raisedHi : Col.raised);
  cv->rrect(r, 4, bg);
  cv->textBox(font, r, label, on ? Col.accentText : (h ? Col.text : Col.textDim), ALIGN_CENTER);
  return fire;
}

bool Ui::iconButton(u32 id, Rect r, int icon, bool on, const char*) {
  bool h = mouseIn(r);
  if (h) hot = id;
  bool fire = h && in->pressed[0];
  if (Col.studio) {
    cv->studioKey(r, on ? Col.accent : h ? Col.raisedHi : Col.raised, h && in->down[0]);
    float s = Max(1,Min(r.w,r.h)-4);
    DrawIcon(cv,icon,r.x+(r.w-s)*.5f,r.y+(r.h-s)*.5f,s,on ? Col.onAccent : Col.btnInk);
    return fire;
  }
  if (Col.hifi) {
    HifiButtonFace(*cv, r, on ? MixColor(Col.raised, Col.accent, .30f) : (h ? Col.raisedHi : Col.raised),
                   on, h, active == id && in->down[0]);
    int s = Min(r.w, r.h) - (r.w > r.h ? 7 : 3);
    DrawIcon(cv, icon, r.x + (r.w - s) * .5f, r.y + (r.h - s) * .5f, (float)s,
             on ? Col.inkDark : (h ? Col.inkDark : Col.btnInk));
    return fire;
  }
  if (on) cv->rrect(r, 4, Col.accent);
  else if (h) cv->rrect(r, 4, Col.raisedHi);
  int s = Min(r.w, r.h);
  DrawIcon(cv, icon, r.x + (r.w - s) * 0.5f, r.y + (r.h - s) * 0.5f, (float)s, on ? Col.accentText : (h ? Col.text : Col.textDim));
  return fire;
}

bool Ui::segmented(u32 id, Rect r, const char* const* labels, int n, int* sel, int font) {
  bool changed = false;
  if (Col.hifi) {
    cv->rrect(Rect(r.x + 1, r.y + 2, r.w, r.h), 3.f, 0x35000000);
    cv->rrect(r, 3.f, Col.knobTrack);
    cv->metal(r.inset(1), Col.raised);
    float cw = (float)r.w / n;
    for (int i = 0; i < n; i++) {
      Rect c(r.x + (int)(i * cw), r.y, (int)((i + 1) * cw) - (int)(i * cw), r.h);
      bool h = mouseIn(c);
      if (h) hot = id + i;
      if (h && in->pressed[0] && *sel != i) { *sel = i; changed = true; }
      if (*sel == i || h) {
        Rect face = c.inset(1);
        HifiButtonFace(*cv, face, *sel == i ? MixColor(Col.raised, Col.accent, .22f) : Col.raisedHi,
                       *sel == i, h, active == id + i && in->down[0]);
      }
      cv->textBox(font, c, labels[i], *sel == i ? Col.inkDark : (h ? Col.inkDark : Col.btnInk), ALIGN_CENTER);
      if (i > 0) cv->vline(c.x, c.y + 3, c.b() - 3, MixColor(Col.knobTrack, Col.raised, .35f));
    }
    return changed;
  }
  cv->rrect(r, 4, Col.raised);
  float cw = (float)r.w / n;
  for (int i = 0; i < n; i++) {
    Rect c(r.x + (int)(i * cw), r.y, (int)((i + 1) * cw) - (int)(i * cw), r.h);
    bool h = mouseIn(c);
    if (h) hot = id + i;
    if (h && in->pressed[0] && *sel != i) { *sel = i; changed = true; }
    if (Col.studio) cv->studioKey(c, *sel == i ? Col.accent : h ? Col.raisedHi : Col.raised, h && in->down[0]);
    else if (*sel == i) cv->rrect(c.inset(1), 3, Col.accent);
    else if (h) cv->rrect(c.inset(1), 3, Col.raisedHi);
    cv->textBox(font, c, labels[i], *sel == i ? Col.accentText : (h ? Col.text : Col.textDim), ALIGN_CENTER);
  }
  return changed;
}

// 9.14: drawn knobs are kept (premultiplied pixels keyed by everything that shapes them), so a frame that redraws the
// whole editor at 60 fps only pays for the knobs that changed
namespace {
struct KnobImg {
  u32 key[10];
  int w = 0, h = 0, ox = 0, oy = 0;   // pixel box relative to floor(centre)
  u32* px = nullptr;                  // premultiplied ARGB
  unsigned used = 0;
};
const int kKnobImgs = 256;
KnobImg gKnobImg[kKnobImgs];
unsigned gKnobClock = 0;
u32 FBits(float f) { u32 u; memcpy(&u, &f, 4); return u; }
KnobImg* KnobFind(const u32* key, bool* hit) {
  u32 h = 2166136261u;
  for (int i = 0; i < 10; i++) h = (h ^ key[i]) * 16777619u;
  KnobImg* oldest = nullptr;
  for (int i = 0; i < 8; i++) {   // 8-way: probe a few places, take the least recently used on a miss
    KnobImg& k = gKnobImg[(h + i * 0x9E37u) & (kKnobImgs - 1)];
    if (k.px && !memcmp(k.key, key, sizeof k.key)) { *hit = true; k.used = ++gKnobClock; return &k; }
    if (!oldest || !k.px || k.used < oldest->used) oldest = &k;
    if (!k.px) break;
  }
  *hit = false;
  memcpy(oldest->key, key, sizeof oldest->key);
  oldest->used = ++gKnobClock;
  return oldest;
}
}   // namespace
// 9.91: the decor skins' knobs - painted by their own code once per look (on black and on white: the difference is each
// pixel's cover), kept premultiplied with their soft edges, 8-way with the least recently used thrown out (as above)
struct PicSlot { u32 key[12]; int w, h; u32* px; unsigned used; };
static const int kPicSlots = 512;
static PicSlot sPic[kPicSlots];
void PicCached(Canvas& cv, float cx, float cy, float rad, const u32 key9[9], PicPaint fn, void* ud) {
  const float S = cv.sc;
  float pcx = (cx + cv.tx) * S, pcy = (cy + cv.ty) * S, PR = rad * S;
  int x0 = (int)floorf(pcx - PR), y0 = (int)floorf(pcy - PR), w = (int)ceilf(pcx + PR) - x0, h = (int)ceilf(pcy + PR) - y0;
  if (w <= 0 || h <= 0 || w > 512 || h > 512) { fn(cv, cx, cy, ud); return; }
  int fx = (int)floorf(pcx), fy = (int)floorf(pcy);
  u32 key[12];
  memcpy(key, key9, 9 * sizeof(u32));
  key[9] = FBits(S); key[10] = FBits(pcx - fx); key[11] = FBits(pcy - fy);
  u32 hsh = 2166136261u;
  for (int i = 0; i < 12; i++)
    for (int b = 0; b < 32; b += 8) hsh = (hsh ^ ((key[i] >> b) & 255)) * 16777619u;
  hsh ^= hsh >> 15; hsh *= 0x2C1B3C6Du; hsh ^= hsh >> 12;
  PicSlot* k = nullptr;
  PicSlot* oldest = nullptr;
  for (int i = 0; i < 8; i++) {
    PicSlot& c = sPic[(hsh + i * 0x9E37u) & (kPicSlots - 1)];
    if (c.px && c.w == w && c.h == h && !memcmp(c.key, key, sizeof key)) { k = &c; break; }
    if (!oldest || !c.px || (oldest->px && c.used < oldest->used)) oldest = &c;
    if (!c.px) break;
  }
  if (!k) {
    u32* pic = (u32*)malloc((size_t)w * h * 4);
    u32* wh = (u32*)malloc((size_t)w * h * 4);
    if (!pic || !wh) { free(pic); free(wh); fn(cv, cx, cy, ud); return; }
    for (int pass = 0; pass < 2; pass++) {
      Canvas t;
      t.px = pass ? wh : pic;
      memset(t.px, pass ? 0xFF : 0, (size_t)w * h * 4);
      t.w = w; t.h = h; t.lw = w; t.lh = h; t.sc = S; t.si = cv.si; t.clip = Rect(0, 0, w, h);
      fn(t, cx + cv.tx - x0 / S, cy + cv.ty - y0 / S, ud);
      t.px = nullptr;   // (ours: the canvas must not free it)
    }
    for (int i = 0; i < w * h; i++) {
      int b = (pic[i] >> 8) & 255, wv = (wh[i] >> 8) & 255;
      pic[i] = (pic[i] & 0xFFFFFF) | ((u32)Clamp(255 - (wv - b), 0, 255) << 24);
    }
    free(wh);
    k = oldest;
    free(k->px);
    k->px = pic; k->w = w; k->h = h;
    memcpy(k->key, key, sizeof key);   // (the key only once the picture is whole)
  }
  k->used = ++gKnobClock;
  for (int y = 0; y < k->h; y++) {
    int Y = y0 + y;
    if (Y < cv.clip.y || Y >= cv.clip.b() || Y < 0 || Y >= cv.h) continue;
    const u32* sp = k->px + y * k->w;
    for (int x = 0; x < k->w; x++) {
      int X = x0 + x;
      u32 c = sp[x], a = c >> 24;
      if (!a || X < cv.clip.x || X >= cv.clip.r() || X < 0 || X >= cv.w) continue;
      u32& d = cv.px[Y * cv.w + X];
      if (a >= 255) { d = c & 0xFFFFFF; continue; }
      u32 ia = 255 - a;
      u32 r = ((c >> 16) & 255) + (((d >> 16) & 255) * ia + 127) / 255, g = ((c >> 8) & 255) + (((d >> 8) & 255) * ia + 127) / 255,
          b = (c & 255) + ((d & 255) * ia + 127) / 255;
      d = (Min(r, 255u) << 16) | (Min(g, 255u) << 8) | Min(b, 255u);
    }
  }
}
namespace {
// one pixel's layers composited over transparent (the same result as blending them onto the canvas one after the other)
inline void Over(u32& d, u32 c, int cover) {
  c = StyleMap(c);
  int a = ((c >> 24) * cover + 127) / 255;
  if (a <= 0) return;
  int ia = 255 - a;
  u32 da = d >> 24, dr = (d >> 16) & 255, dg = (d >> 8) & 255, db = d & 255;
  u32 r = (((c >> 16) & 255) * a + dr * ia + 127) / 255, g = (((c >> 8) & 255) * a + dg * ia + 127) / 255, b = ((c & 255) * a + db * ia + 127) / 255;
  u32 na = (u32)a + (da * ia + 127) / 255;
  d = (Min(na, 255u) << 24) | (r << 16) | (g << 8) | b;
}
void KnobBlit(Canvas& cv, const KnobImg& k, int bx, int by) {
  for (int y = 0; y < k.h; y++) {
    int Y = by + y;
    if (Y < cv.clip.y || Y >= cv.clip.b()) continue;
    const u32* s = k.px + y * k.w;
    for (int x = 0; x < k.w; x++) {
      int X = bx + x;
      u32 c = s[x], a = c >> 24;
      if (!a || X < cv.clip.x || X >= cv.clip.r()) continue;
      u32& d = cv.px[Y * cv.w + X];
      if (a >= 255) { d = c & 0xFFFFFF; continue; }
      u32 ia = 255 - a;
      u32 r = ((c >> 16) & 255) + (((d >> 16) & 255) * ia + 127) / 255, g = ((c >> 8) & 255) + (((d >> 8) & 255) * ia + 127) / 255,
          b = (c & 255) + ((d & 255) * ia + 127) / 255;
      d = (Min(r, 255u) << 16) | (Min(g, 255u) << 8) | Min(b, 255u);
    }
  }
}
}   // namespace

// the classic knob: a dark ring with a keyhole slot at the bottom inside a lighter halo (large knobs); the value shows as a
// blue arc on the halo while it is away from its default or under the mouse
bool gKnobQuiet = false;
bool gKnobArc = false;   // 10.11: a quiet knob that still shows its value arc (the graph's Variance, set away from 0)
bool gKnobDark = false;
bool gKnobMix = false;
bool gKnobFx = false;
float gKnobFrom = -1.f;
float gKnobHov = -1.f;
void KnobLook(Canvas& cv, float cx, float cy, int size, float n, float from, bool hot, bool act, bool moved) {
  // 9.83: how lit the knob is under the mouse (0..1, fading - Ui::knob's glide; otherwise on / off), in eighths
  float hv = gKnobHov >= 0.f ? gKnobHov : hot || act ? 1.f : 0.f;
  gKnobHov = -1.f;
  if (gKnobQuiet) hot = act = moved = false, hv = 0.f;
  if (gKnobArc) moved = true;
  hv = roundf(Clamp(hv, 0.f, 1.f) * 8.f) / 8.f;
  if (Col.hifi) {
    const float r = size * .5f, a0 = -.75f * kPi, a1 = .75f * kPi;
    const float a = a0 + (a1 - a0) * n, start = a0 + (a1 - a0) * from;
    const float cap = Max(1.f, r - (size >= 24 ? 5.f : 2.f));
    const int spriteSize = Max(8, size + 8);
    cv.sprite(Rect((int)lroundf(cx) - spriteSize / 2, (int)lroundf(cy) - spriteSize / 2,
                   spriteSize, spriteSize), kHifiKnobPx, 128, 128);
    if (size >= 22) {
      for (int i = 0; i <= 10; ++i) {
        const float q = a0 + (a1 - a0) * i / 10.f;
        const float outer = r - 1.6f, inner = outer - (i % 2 == 0 ? 2.4f : 1.2f);
        cv.line(cx + sinf(q) * inner, cy - cosf(q) * inner,
                cx + sinf(q) * outer, cy - cosf(q) * outer, 1.f,
                i / 10.f <= n ? Col.accent : Col.lineHi);
      }
    }
    if (!gKnobQuiet) cv.arc(cx, cy, r - 2.8f, 2.f, Min(start, a), Max(start, a), act ? Col.accentHi : Col.knobValue);
    const float dx = sinf(a), dy = -cosf(a);
    const float px = cosf(a), py = sinf(a), x0 = cx + dx * cap * .18f, y0 = cy + dy * cap * .18f;
    // Extend the black value wedge almost to the metal face edge.
    const float x1 = cx + dx * cap * .98f, y1 = cy + dy * cap * .98f;
    const float w0 = .6f, w1 = size >= 24 ? 1.8f : 1.3f;
    const float ax = x0 + px * w0, ay = y0 + py * w0, bx = x0 - px * w0, by = y0 - py * w0;
    const float cx1 = x1 + px * w1, cy1 = y1 + py * w1, dx1 = x1 - px * w1, dy1 = y1 - py * w1;
    cv.tri(ax, ay, bx, by, cx1, cy1, 0xFF111111);
    cv.tri(cx1, cy1, bx, by, dx1, dy1, 0xFF111111);
    return;
  }
  if (Col.studio) {
    // The marker rotates on the cap. The photographed light stays fixed.
    const float r = size*.5f, angle = (n-.5f)*1.5f*kPi, start = (from-.5f)*1.5f*kPi;
    const int side = Max(10, (int)lroundf(size*1.10f));
    const int res = side*cv.sc <= 34 ? 32 : side*cv.sc <= 70 ? 64 : 128;
    const Rect dest((int)lroundf(cx-side*.483f), (int)lroundf(cy-side*.463f), side, side);
    cv.sprite(dest, res == 32 ? kStudioDial32 : res == 64 ? kStudioDial64 : kStudioDial128, res, res);
    if (!gKnobQuiet) {
      cv.arc(cx,cy,r-.5f,1.1f,-.75f*kPi,.75f*kPi,0x90443F39);
      cv.arc(cx,cy,r-.5f,act ? 2.4f : 1.65f,Min(start,angle),Max(start,angle),act ? Col.recBtn : Col.knobValue);
    }
    const float x = dest.x + side*.483f, y = dest.y + side*.374f;
    const float dx = sinf(angle)*side*.299f, dy = -cosf(angle)*side*.282f;
    const float stroke = Max(1.6f, size*.065f);
    cv.line(x+dx*.16f,y+dy*.16f,x+dx*.92f,y+dy*.92f,stroke+.8f,0xFFF9EBD0);
    cv.line(x+dx*.16f,y+dy*.16f,x+dx*.92f,y+dy*.92f,stroke,act || hv>.1f ? 0xFF245972 : 0xFFAE3926);
    return;
  }
  if (Col.spectrum || Col.synthwave) {
    const float r = size * .5f, a0 = -.75f * kPi, a1 = .75f * kPi;
    const float angle = a0 + (a1 - a0) * n, start = a0 + (a1 - a0) * from;
    const float body = r - (size >= 24 ? 5.f : 2.f);
    const u32 dark = Col.synthwave ? Col.lineHi : Col.spectrum ? 0xFFB6C7D8 : MixColor(Col.accent, 0xFF21151A, .40f);
    if (size >= 24) {
      for (int i = 0; i <= 16; ++i) {
        float a = a0 + (a1 - a0) * i / 16.f;
        float inner = r - (i % 4 == 0 ? 2.8f : 1.8f);
        cv.line(cx + sinf(a) * inner, cy - cosf(a) * inner,
                cx + sinf(a) * r, cy - cosf(a) * r, .9f, Col.lineHi);
      }
    }
    cv.circle(cx + .6f, cy + 1.f, body + .5f, MixColor(Col.panel, dark, .38f));
    cv.circle(cx, cy, body, dark);
    for (int i = 0; i < 7; ++i) {
      float rr = body - 1.f - i * Max(.15f, body / 11.f);
      if (rr > 0) cv.circle(cx - i * .06f, cy - i * .10f, rr,
          MixColor(Col.knobBodyHi, Col.knobBody, .18f + i * .085f + hv * .04f));
    }
    if (!gKnobQuiet) {
      cv.arc(cx, cy, r - (size >= 24 ? 3.8f : .8f), 1.8f,
             Min(start, angle), Max(start, angle), act ? Col.accentHi : Col.accent);
    }
    float dx = sinf(angle), dy = -cosf(angle);
    cv.line(cx + dx * body * .27f, cy + dy * body * .27f,
            cx + dx * body * .82f, cy + dy * body * .82f, size >= 24 ? 2.f : 1.3f, Col.synthwave ? (act ? Col.accent : Col.knobValue) : dark);
    return;
  }
  if (Col.flatControls) {
    const float r = size * 0.5f, body = r - (size >= 24 ? 3.f : 1.f);
    const float angle = (n - 0.5f) * 1.5f * kPi;
    const u32 face = gKnobQuiet ? MixColor(Col.knobBody, Col.lineHi, 0.5f)
                                : MixColor(Col.knobBody, Col.knobBodyHi, hv);
    cv.circle(cx, cy, body, face);
    if (size >= 24) cv.ring(cx, cy, r - 1.f, 1.f, Col.lineHi);
    if (!gKnobQuiet) {
      float start = (from - 0.5f) * 1.5f * kPi;
      if (act || moved || hv > 0.f)
        cv.arc(cx, cy, r - 1.f, 2.f, Min(start, angle), Max(start, angle), Col.accent);
    }
    const float dx = sinf(angle), dy = -cosf(angle);
    cv.line(cx + dx * body * 0.2f, cy + dy * body * 0.2f, cx + dx * (body - 1), cy + dy * (body - 1), 1.8f, Col.inkLight);
    return;
  }
  if (Col.decor == DECOR_ARCADE) { ArcadeKnob(cv, cx, cy, size, n, from, hv, act, moved || act || hv > 0.f || Col.knobArcAlways, gKnobQuiet); return; }
  if (Col.decor == DECOR_HEAT) { HeatKnob(cv, cx, cy, size, n, from, hv, true, gKnobQuiet); return; }
  if (Col.decor == DECOR_BRICKS) { BricksKnob(cv, cx, cy, size, n, from, hv, act, moved || act || hv > 0.f || (Col.knobArcAlways && !gKnobQuiet), (gKnobDark ? 1 : 0) | (gKnobMix ? 2 : 0) | (gKnobQuiet ? 4 : 0)); return; }
  const float S = cv.sc;   // drawn per physical pixel (4 x 4 samples each)
  float R = size * 0.5f;
  const bool dark = gKnobDark;
  bool halo = size >= 24 && !dark;
  // centres are on pixel edges (an even-sized knob covers whole pixels)
  float rb = halo ? R * 0.743f : R - 0.5f, rh = halo || dark ? R * 0.34f : R * 0.42f;
  // 11.28 (as designed): the effects' knobs - the travel from the start (bipolar ones too) to the value filled dark on
  // the body, always, no arc on the halo; a small navy dot on the halo at the value; 40 px and up, a black dot ringed in
  // white on the body at the value
  const bool fxs = gKnobFx && halo && !gKnobMix;
  if (fxs) from = gKnobFrom >= 0.f ? gKnobFrom : 0.f;   // (a bipolar one too, as designed)
  const u32 fillC = StyleFixed(0xFF484C4E, 0xFF484C4E);
  u32 haloC = Col.knobHalo ? Col.knobHalo : MixColor(Col.panel, 0xFF000000, 0.135f);   // knobs with a halo always sit on the panel
  u32 body = dark ? StyleFixed(0xFF4A4E4F, 0xFF4A4E4F) : halo && gKnobMix ? StyleFixed(0xFF0D0D0D, 0xFF0D0D0D) : halo ? Col.knobBody : Col.raised;
  // 11.28 (measured): HEIST Dark's effect knobs are black in a lighter halo; Input (light skin) is paler, as designed
  if (fxs && !StyleLight() && gKnobFrom < 0.f) { body = 0xFF0C0C0C; haloC = 0xFF7B7B7B; }
  if (fxs && StyleLight() && gKnobFrom >= 0.f) { body = StyleFixed(0xFFA5ABAE, 0xFFA5ABAE); haloC = StyleFixed(0xFFDADEE0, 0xFFDADEE0); }
  if (hv > 0.f) body = MixStyled(body, MixColor(body, 0xFFFFFFFF, 0.06f), hv);
  const float a0 = -kPi * 0.75f, a1 = kPi * 0.75f;
  float an = a0 + (a1 - a0) * n, af = a0 + (a1 - a0) * from;
  const bool arcAlways = moved || act || (Col.knobArcAlways && !gKnobQuiet) || (fxs && !gKnobQuiet);   // (shown whatever the mouse does)
  bool showArc = arcAlways || hv > 0.f;
  u32 arcC = act ? Col.accentHi : Col.accent;
  if (!arcAlways && hv < 1.f) arcC = halo ? MixStyled(haloC, arcC, hv) : WithA(arcC, (int)lroundf(255 * hv));   // (fading in / out)
  // (11.28: a fill that reaches an end of the travel runs on round to the slot)
  auto fillAng = [&](float v) { return v <= 0.0005f ? -kPi - 0.01f : v >= 0.9995f ? kPi + 0.01f : a0 + (a1 - a0) * v; };
  const float fa0 = fillAng(from), fa1 = fillAng(n);
  float pcx = (cx + cv.tx) * S, pcy = (cy + cv.ty) * S, PR = R * S, prb = rb * S, prh = rh * S;
  int x0 = (int)floorf(pcx - PR - 1), x1 = (int)ceilf(pcx + PR + 1), y0 = (int)floorf(pcy - PR - 1), y1 = (int)ceilf(pcy + PR + 1);
  // the cache key: size, scale, where the centre falls inside its pixel, the arc, the colours (as mapped by the style)
  int fx = (int)floorf(pcx), fy = (int)floorf(pcy);
  u32 key[10] = {(u32)size | (halo ? 0x10000u : 0) | (showArc ? 0x20000u : 0) | (dark ? 0x40000u : 0) | (fxs ? 0x80000u : 0), FBits(S), FBits(pcx - fx), FBits(pcy - fy),
                 showArc ? FBits(an) : 0, showArc ? FBits(af) : 0, StyleMap(body), StyleMap(haloC), showArc ? StyleMap(fxs ? fillC : arcC) : 0, 0x6B6E6F62};
  bool hit;
  KnobImg* k = KnobFind(key, &hit);
  if (!hit) {
    int w = x1 - x0, h = y1 - y0;
    free(k->px);
    k->px = (u32*)calloc((size_t)w * h, 4);
    k->w = w; k->h = h; k->ox = x0 - fx; k->oy = y0 - fy;
    for (int y = y0; y < y1; y++)
      for (int x = x0; x < x1; x++) {
        int cb = 0, chal = 0, carc = 0;
        for (int sy = 0; sy < 4; sy++)
          for (int sx = 0; sx < 4; sx++) {
            float px = x + (sx + 0.5f) * 0.25f - pcx, py = y + (sy + 0.5f) * 0.25f - pcy;
            float d = sqrtf(px * px + py * py);
            if (d > PR) continue;
            float ax = fabsf(px), ly = py / S;   // ly: logical offset (the slot widens downwards)
            if (d <= prb) {
              if (d < prh) continue;
              if (py > 0 && ax < S * (halo || dark ? 1.2f + 0.2f * ly : 2.f)) continue;   // the keyhole slot
              if (fxs && showArc) {
                float a = atan2f(px, -py);
                if (a >= Min(fa0, fa1) - 0.001f && a <= Max(fa0, fa1) + 0.001f) { carc++; continue; }
              }
              cb++;
            } else if (halo) {
              if (py > 0 && ax < S * (1.2f + 0.3f * ly)) continue;
              if (showArc && !fxs) {
                float a = atan2f(px, -py);
                if (a >= Min(af, an) - 0.001f && a <= Max(af, an) + 0.001f) { carc++; continue; }
              }
              chal++;
            }
          }
        u32& d = k->px[(y - y0) * w + (x - x0)];
        if (cb) Over(d, body, cb * 255 / 16);
        if (chal) Over(d, haloC, chal * 255 / 16);
        if (carc) Over(d, fxs ? fillC : arcC, carc * 255 / 16);
      }
  }
  KnobBlit(cv, *k, fx + k->ox, fy + k->oy);
  if (fxs && showArc) {
    const float ux = sinf(an), uy = -cosf(an);
    if (size >= 40) {   // (the pointer: on the middle of the body ring)
      const float rp = (rh + rb) * 0.5f;
      cv.circle(cx + ux * rp, cy + uy * rp, R * 0.2f, StyleFixed(0xFFEDF1F3, 0xFFEDF1F2));
      cv.circle(cx + ux * rp, cy + uy * rp, R * 0.14f, StyleFixed(0xFF262A2B, 0xFF262A2B));
    }
    const float rd = (rb + R) * 0.5f;   // (the dot: not on a knob at its start / centre)
    if (fabsf(n - from) > 0.0005f) cv.circle(cx + ux * rd, cy + uy * rd, size >= 40 ? 1.5f : 1.2f, StyleFixed(0xFF34475A, 0xFF34475A));
  }
  if (!halo && showArc) cv.arc(cx, cy, R + 1.5f, 1.5f, Min(af, an), Max(af, an) + 0.02f, arcC);   // 9.48: a small knob away from its default shows its arc too
  if (halo && gKnobMix) {   // 9.80 (as designed): the mixer's knobs mark where their travel starts (a bipolar one's centre)
    float ux = sinf(af), uy = -cosf(af), vx = -uy, vy = ux, r0 = rb + 0.2f, r1 = R - 0.2f, hw = 1.f;
    float qx[4] = {cx + ux * r0 - vx * hw, cx + ux * r1 - vx * hw, cx + ux * r1 + vx * hw, cx + ux * r0 + vx * hw};
    float qy[4] = {cy + uy * r0 - vy * hw, cy + uy * r1 - vy * hw, cy + uy * r1 + vy * hw, cy + uy * r0 + vy * hw};
    u32 mc = StyleFixed(0xFF30485C, 0xFF30485C);
    cv.tri(qx[0], qy[0], qx[1], qy[1], qx[2], qy[2], mc);
    cv.tri(qx[0], qy[0], qx[2], qy[2], qx[3], qy[3], mc);
  }
}

// the classic knob while a modulation source is picked (the layer has a sample): a black body with the value filled in grey
// (from the start, or the centre of a bipolar knob), a blue-grey halo, a hollow ring at the value, a black dot where the
// modulation reaches (the halo lit between) and a small dark mark at the start of the travel
void ModKnobLook(Canvas& cv, float cx, float cy, int size, float n, float from, float target, float hot) {
  if (Col.studio) {
    KnobLook(cv,cx,cy,size,n,from,hot>0,false,false);
    if (target >= 0.f && fabsf(target-n) > .002f) {
      const float a = (n-.5f)*1.5f*kPi, b = (target-.5f)*1.5f*kPi, r = size*.5f+1;
      cv.arc(cx,cy,r,2.4f,Min(a,b),Max(a,b),Col.accent);
      cv.circle(cx+sinf(b)*r,cy-cosf(b)*r,1.8f,Col.inkDark);
    }
    return;
  }
  if (Col.decor == DECOR_HEAT) { HeatModKnob(cv, cx, cy, size, n, target, hot); return; }
  if (Col.decor) {   // 9.91: the playful skins keep their own knob here, with the depth as a second arc on its ring
    if (Col.decor == DECOR_BRICKS) {   // Bricks, a source armed: every knob it can move wears a ring of small studs (a socket) round its
      // travel; a depth is a navy bar clicked onto that ring, from the value to where the source takes it, a white-eyed stud at its end.
      // Small knobs drop their value arc meanwhile (the pointer dot still shows the value), so nothing crowds them
      const bool small = size < 24;
      BricksKnob(cv, cx, cy, size, n, from, hot, false, !small, 0);
      const float a0 = -kPi * 0.75f, a1 = kPi * 0.75f, mr = size * 0.5f + (small ? 3.5f : 2.5f);
      const int nd = small ? 7 : 13;
      for (int k = 0; k < nd; k++) { float a = a0 + (a1 - a0) * k / (nd - 1); cv.circle(cx + sinf(a) * mr, cy - cosf(a) * mr, small ? 1.f : 1.2f, 0xFF8089A3); }
      if (target >= 0.f && fabsf(target - n) > 0.002f) {
        float an = a0 + (a1 - a0) * n, at = a0 + (a1 - a0) * target;
        cv.arc(cx, cy, mr, small ? 2.2f : 2.8f, Min(an, at), Max(an, at), BrDk(0xFF2E3648, 0xFFB4BCC8));   // (10.21, Bricks Dark: light marks on the slate)
        cv.circle(cx + sinf(at) * mr, cy - cosf(at) * mr, small ? 2.8f : 3.4f, BrDk(0xFF2E3648, 0xFFB4BCC8));
        cv.circle(cx + sinf(at) * mr, cy - cosf(at) * mr, small ? 1.3f : 1.7f, 0xFFFFFFFF);
      }
      return;
    }
    else ArcadeKnob(cv, cx, cy, size, n, from, hot, false, true, false);
    if (target >= 0.f && fabsf(target - n) > 0.002f) {
      const float a0 = -kPi * 0.75f, a1 = kPi * 0.75f, an = a0 + (a1 - a0) * n, at = a0 + (a1 - a0) * target;
      const float mr = size >= 24 ? size * 0.5f - 2.f : size * 0.5f + 1.5f;
      // Arcade (the only skin left here): the depth - a lime arc with an ink edge from the value to where the source takes it, a lime bead there
      cv.arc(cx, cy, mr, 4.6f, Min(an, at) - 0.03f, Max(an, at) + 0.03f, 0xFF14151C);
      cv.arc(cx, cy, mr, 2.6f, Min(an, at), Max(an, at), Col.decorDark ? 0xFFA6F02A : 0xFF5A9E12);   // (10.23: Arcade - a deeper green on the paper; lime was lost on it)
      cv.circle(cx + sinf(at) * mr, cy - cosf(at) * mr, 3.6f, 0xFF14151C);
      cv.circle(cx + sinf(at) * mr, cy - cosf(at) * mr, 2.3f, 0xFFE0FF8A);
    }
    return;
  }
  const float S = cv.sc;
  float R = size * 0.5f;
  float rb = R * 0.743f, rh = R * 0.34f;
  const int hq = (int)lroundf(Clamp(hot, 0.f, 1.f) * 8);   // (9.83: the hover light fades in eighths - few pictures to keep)
  const u32 haloC = 0xFF808A94, bodyC = MixStyled(0xFF0C0C0C, 0xFF161616, hq / 8.f), fillC = 0xFF484C4E, litC = 0xFFA4BCD2;
  const float a0 = -kPi * 0.75f, a1 = kPi * 0.75f;
  float an = a0 + (a1 - a0) * n, af = a0 + (a1 - a0) * from;
  bool hasT = target >= 0.f && fabsf(target - n) > 0.002f;
  float at = a0 + (a1 - a0) * (hasT ? target : n);
  float pcx = (cx + cv.tx) * S, pcy = (cy + cv.ty) * S, PR = R * S, prb = rb * S, prh = rh * S;
  int x0 = (int)floorf(pcx - PR - 1), x1 = (int)ceilf(pcx + PR + 1), y0 = (int)floorf(pcy - PR - 1), y1 = (int)ceilf(pcy + PR + 1);
  int fx = (int)floorf(pcx), fy = (int)floorf(pcy);
  u32 key[10] = {(u32)size | 0x40000u | ((u32)hq << 21) | (hasT ? 0x100000u : 0), FBits(S), FBits(pcx - fx), FBits(pcy - fy), FBits(an), FBits(af),
                 hasT ? FBits(at) : 0, StyleMap(bodyC), StyleMap(haloC), 0x6B6D6F64};
  bool hit;
  KnobImg* k = KnobFind(key, &hit);
  if (!hit) {
    int w = x1 - x0, h = y1 - y0;
    free(k->px);
    k->px = (u32*)calloc((size_t)w * h, 4);
    k->w = w; k->h = h; k->ox = x0 - fx; k->oy = y0 - fy;
    for (int y = y0; y < y1; y++)
      for (int x = x0; x < x1; x++) {
        int cb = 0, cf = 0, chal = 0, clit = 0;
        for (int sy = 0; sy < 4; sy++)
          for (int sx = 0; sx < 4; sx++) {
            float px = x + (sx + 0.5f) * 0.25f - pcx, py = y + (sy + 0.5f) * 0.25f - pcy;
            float d = sqrtf(px * px + py * py);
            if (d > PR) continue;
            float ax = fabsf(px), ly = py / S;
            float a = atan2f(px, -py);
            if (d <= prb) {
              if (d < prh) continue;
              if (py > 0 && ax < S * (1.2f + 0.2f * ly)) continue;   // the keyhole slot
              if (a >= Min(af, an) - 0.001f && a <= Max(af, an) + 0.001f && fabsf(an - af) > 0.01f) cf++;
              else cb++;
            } else {
              if (py > 0 && ax < S * (1.2f + 0.3f * ly)) continue;
              if (hasT && a >= Min(an, at) - 0.001f && a <= Max(an, at) + 0.001f) clit++;
              else chal++;
            }
          }
        u32& d = k->px[(y - y0) * w + (x - x0)];
        if (cb) Over(d, bodyC, cb * 255 / 16);
        if (cf) Over(d, fillC, cf * 255 / 16);
        if (chal) Over(d, haloC, chal * 255 / 16);
        if (clit) Over(d, litC, clit * 255 / 16);
      }
  }
  KnobBlit(cv, *k, fx + k->ox, fy + k->oy);
  // the start mark, the hollow ring at the value and the dot where the modulation reaches
  float rm = (rb + R) * 0.5f, ts = Max(1.5f, size * 0.045f);
  {   // the start mark: a small square on the halo, turned with it (classic)
    float mx = cx + sinf(a0) * rm, my = cy - cosf(a0) * rm, hs = Max(1.3f, size * 0.038f);
    float ux = cosf(a0) * hs, uy = sinf(a0) * hs, vx = -uy, vy = ux;   // along and across the ring
    float qx[4] = {mx - ux - vx, mx + ux - vx, mx + ux + vx, mx - ux + vx}, qy[4] = {my - uy - vy, my + uy - vy, my + uy + vy, my - uy + vy};
    cv.tri(qx[0], qy[0], qx[1], qy[1], qx[2], qy[2], 0xFF2E4655);
    cv.tri(qx[0], qy[0], qx[2], qy[2], qx[3], qy[3], 0xFF2E4655);
    (void)ts;
  }
  float rp = (rh + rb) * 0.5f, rt = Max(3.f, size * 0.085f);
  float tx = cx + sinf(an) * rp, ty = cy - cosf(an) * rp;
  cv.circle(tx, ty, rt, bodyC);
  cv.ring(tx, ty, rt - 0.9f, 1.9f, 0xFFA8A8A8);
  cv.circle(cx + sinf(at) * (R - 1.2f), cy - cosf(at) * (R - 1.2f), Max(1.1f, size * 0.036f), 0xFF0C0C0C);
}

bool Ui::ctlHook(u32 id, Rect hit, float* v, float mn, float mx, float def, float curve, void (*fmt)(float, char*)) {
  bool changed = false;
  if (ctlPendId == id && id) {
    float lo = Min(mn, mx), hi = Max(mn, mx);
    float nv = ctlPendAct == 1 ? def : Clamp(ctlPendVal, lo, hi);
    if (nv != *v) { *v = nv; changed = true; }
    ctlPendId = 0;
  }
  if (ctlEditId == id && id) { ctlEdit.r = Rect(hit.x + ox, hit.y + oy, hit.w, hit.h); ctlEdit.v = *v; ctlEdit.mn = mn; ctlEdit.mx = mx; ctlEdit.curve = curve; ctlEdit.fmt = fmt; ctlEdit.ctx = fmtCtx; ctlEdit.frame = frameNo; }
  if (id && !knobNoMenu && mouseIn(hit) && in->pressed[1]) { ctlMenuId = id; in->pressed[1] = false; }
  return changed;
}

bool Ui::knob(u32 id, int cx, int cy, const char* label, float* v, float mn, float mx, float def, bool bipolar,
              void (*fmt)(float, char*), float curve, int size) {
  float r = size * 0.5f;
  Rect hit(cx - (int)r - 6, cy - (int)r - 14, (int)(2 * r) + 12, (int)(2 * r) + 30);
  if (knobTight) hit = Rect(cx - (int)r - 2, cy - (int)r - 2, (int)(2 * r) + 4, (int)(2 * r) + 4);
  bool h = mouseIn(hit);
  if (h) hot = id;
  bool changed = ctlHook(id, Rect(cx - (int)r - 2, cy - (int)r - 2, (int)(2 * r) + 4, (int)(2 * r) + 4), v, mn, mx, def, curve, fmt);
  // normalised position (curve > 1 gives finer control at the low end)
  auto toN = [&](float val) { return KnobValToN(val, mn, mx, curve); };
  auto fromN = [&](float n) { return KnobNToVal(n, mn, mx, curve); };
  if (h && in->dbl && !knobNoDbl) {
    *v = def;
    changed = true;
    active = 0;
  } else if (h && in->pressed[0]) {
    dragStart(id, (float)in->my, toN(*v));
    if (!knobNoRel) relId = id;
  }
  if (active == id) {
    if (in->down[0]) {
      // 9.50: as designed - 200 px end to end, Shift ten times finer (9.81: dragN, as every slider - re-anchored
      // when Shift changes, so nothing jumps)
      float n = dragN(toN(*v), (float)in->my, 0.f, true);
      float nv = fromN(n);
      if (nv != *v) { *v = nv; changed = true; }
    } else active = 0;
  }
  if (h && in->wheel != 0 && active != id) {
    // 9.55 (measured): a wheel notch moves 1/150 of the travel (0.22 dB at Voice Gain's 0 dB)
    float n = Clamp(toN(*v) + in->wheel * (in->shift ? 0.0015f : 0.00667f), 0.f, 1.f);
    *v = fromN(n);
    changed = true;
  }
  // draw
  const float a0 = -kPi * 0.75f, a1 = kPi * 0.75f;
  bool act = active == id;
  // 9.77: on the pattern page the knob glides to its value (9.80: but follows a drag exactly - no lag behind the mouse)
  float n = glide(id ^ 0x6B6E6F62u, toN(*v), act ? 0.0005f : Anim::Value);   // (9.81: on every page)
  float an = a0 + (a1 - a0) * n;
  // 9.83: the hover light fades in and out (Anim::Hover) - the arc, the body, the caption turning into the value
  const float hv = glide(id ^ 0x686F7672u, h || act ? 1.f : 0.f, Anim::Hover);
  if (Col.hstyle) {
    float nd = toN(def);
    gKnobHov = hv;
    KnobLook(*cv, (float)cx, (float)cy, size, n, bipolar ? nd : 0.f, h, act, fabsf(n - nd) > 0.002f);
    if (!label) return changed;
    char buf[32];
    fmt(*v, buf);
    Rect lr(cx - 36, cy + (int)r + 1 + knobLabDy, 72, 14);
    if (hv <= 0.f || hv >= 1.f) cv->textBox(FONT_NORMAL, lr, hv >= 1.f ? buf : label, hv >= 1.f ? Col.text : Col.caption, ALIGN_CENTER);
    else {
      cv->textBox(FONT_NORMAL, lr, label, WithA(Col.caption, (int)lroundf(255 * (1.f - hv))), ALIGN_CENTER);
      cv->textBox(FONT_NORMAL, lr, buf, WithA(Col.text, (int)lroundf(255 * hv)), ALIGN_CENTER);
    }
    return changed;
  }
  cv->arc((float)cx, (float)cy, r - 2, 3.f, a0, a1, Col.knobTrack);
  float from = bipolar ? 0.f : a0;
  if (fabsf(an - from) > 0.01f) cv->arc((float)cx, (float)cy, r - 2, 3.f, Min(from, an), Max(from, an), MixStyled(Col.accent, Col.accentHi, hv));
  cv->circle((float)cx, (float)cy, r - 6.5f, MixStyled(Col.knobBody, Col.knobBodyHi, hv));
  float ix = sinf(an), iy = -cosf(an);
  cv->line(cx + ix * (r - 13), cy + iy * (r - 13), cx + ix * (r - 7.5f), cy + iy * (r - 7.5f), 2.f, Col.text);
  // label above, value below
  if (!label) return changed;   // compact knob: caller shows the value
  cv->textBox(FONT_SMALL, Rect(cx - 34, cy - (int)r - 16, 68, 14), label, Col.textDim, ALIGN_CENTER);
  char buf[32];
  fmt(*v, buf);
  cv->textBox(FONT_SMALL, Rect(cx - 34, cy + (int)r + 1, 68, 14), buf, act || h ? Col.text : Col.knobValue, ALIGN_CENTER);
  return changed;
}

bool Ui::stepper(u32 id, Rect r, int* v, int mn, int mx, void (*fmt)(int, char*)) {
  bool h = mouseIn(r);
  if (h) hot = id;
  bool changed = false;
  Rect lb(r.x, r.y, 16, r.h), rb(r.r() - 16, r.y, 16, r.h);
  int old = *v;
  if (h && in->pressed[0]) {
    if (lb.contains(in->mx, in->my)) {
      *v = Max(mn, *v - 1);
      active = id; dragY0 = (float)in->my; dragV0 = (float)*v;
    } else if (rb.contains(in->mx, in->my)) {
      *v = Min(mx, *v + 1);
      active = id; dragY0 = (float)in->my; dragV0 = (float)*v;
    } else { active = id; dragY0 = (float)in->my; dragV0 = (float)*v; }
  }
  if (active == id) {
    if (in->down[0]) *v = Clamp((int)lroundf(dragV0 + (dragY0 - in->my) / 8.f), mn, mx);
    else active = 0;
  }
  if (h && in->wheel != 0) *v = Clamp(*v + (in->wheel > 0 ? 1 : -1), mn, mx);
  changed = *v != old;
  cv->rrect(r, 4, h || active == id ? Col.raisedHi : Col.raised);
  bool hl = h && lb.contains(in->mx, in->my), hr = h && rb.contains(in->mx, in->my);
  cv->tri(lb.x + 10.f, lb.y + r.h * 0.5f - 3.5f, lb.x + 10.f, lb.y + r.h * 0.5f + 3.5f, lb.x + 5.f, lb.y + r.h * 0.5f, hl ? Col.text : Col.textFaint);
  cv->tri(rb.x + 6.f, rb.y + r.h * 0.5f - 3.5f, rb.x + 6.f, rb.y + r.h * 0.5f + 3.5f, rb.x + 11.f, rb.y + r.h * 0.5f, hr ? Col.text : Col.textFaint);
  char buf[32];
  fmt(*v, buf);
  cv->textBox(FONT_SMALL, Rect(r.x + 16, r.y, r.w - 32, r.h), buf, Col.text, ALIGN_CENTER);
  return changed;
}

bool Ui::hslider(u32 id, Rect r, float* v, float mn, float mx, float def, void (*fmt)(float, char*)) {
  bool h = mouseIn(r);
  if (h) hot = id;
  float old = *v;
  if (h && in->dbl) { *v = def; active = 0; }
  else if (h && in->pressed[0]) dragStart(id, (float)in->mx, (*v - mn) / (mx - mn));   // 9.81: the DAW model (dragN)
  if (active == id) {
    if (in->down[0]) *v = mn + (mx - mn) * dragN((*v - mn) / (mx - mn), (float)in->mx, (float)r.w, false);
    else active = 0;
  }
  if (h && in->wheel != 0) *v = Clamp(*v + in->wheel * (mx - mn) * 0.02f, mn, mx);
  float f = (*v - mn) / (mx - mn);
  if (Col.hifi) {
    cv->rrect(Rect(r.x + 1, r.y + 2, r.w, r.h), 2.f, 0x35000000);
    cv->rrect(r, 2.f, Col.knobTrack);
    Rect face = r.inset(1);
    cv->metal(face, h || active == id ? Col.raisedHi : Col.raised);
    const int trackY = r.b() - 4, trackL = r.x + 5, trackR = r.r() - 5;
    cv->rrect(Rect(trackL, trackY - 1, Max(1, trackR - trackL), 3), 1.5f, Col.meterBg);
    cv->fill(Rect(trackL, trackY, Max(0, (int)lroundf((trackR - trackL) * f)), 1), Col.accent);
    for (int tick = 0; tick <= 8; ++tick) {
      const int x = trackL + (trackR - trackL) * tick / 8;
      cv->vline(x, trackY - (tick % 2 == 0 ? 3 : 2), trackY - 1, Col.lineHi);
    }
    const int x = trackL + (int)lroundf((trackR - trackL) * f);
    Rect thumb(x - 5, r.y + 2, 10, Max(5, r.h - 7));
    cv->rrect(Rect(thumb.x + 1, thumb.y + 1, thumb.w, thumb.h), 1.5f, 0x35000000);
    cv->rrect(thumb, 1.5f, Col.knobTrack);
    cv->metal(thumb.inset(1), Col.knobBodyHi);
    cv->vline(x, thumb.y + 2, thumb.b() - 2, Col.knobValue);
    char buf[32]; fmt(*v, buf);
    cv->textBox(FONT_SMALL, Rect(r.x + 2, r.y, r.w - 4, r.h - 4), buf, Col.inkDark, ALIGN_CENTER);
    return *v != old;
  }
  cv->rrect(r, 4, h || active == id ? Col.raisedHi : Col.raised);
  if (f > 0) cv->rrect((float)r.x, (float)r.y, Max(6.f, r.w * f), (float)r.h, 4, active == id ? Col.sliderFillActive : Col.sliderFill);
  char buf[32];
  fmt(*v, buf);
  cv->textBox(FONT_SMALL, r, buf, Col.text, ALIGN_CENTER);
  return *v != old;
}

// 9.40: the pencil (drawing parts on the Song page) and the eraser (rubbing them out); both platforms build their
// pointers from these
const CursorArt kCursorArt[5] = {
  {{"                ",
    "          ooooo ",
    "         oo###o ",
    "        oo####o ",
    "       oo####oo ",
    "      oo####oo  ",
    "     oo####oo   ",
    "    oo####oo    ",
    "   oo####oo     ",
    "  oo####oo      ",
    " oo####oo       ",
    "oo####oo  ooo   ",
    "o####oo  oo#oo  ",
    "oooooo   o###o  ",
    "         oo#oo  ",
    "          ooo   "}, 1, 12},
  {{"                ",
    "                ",
    "                ",
    "      oooooooo  ",
    "     oo######o  ",
    "    oo######oo  ",
    "   oo######oo   ",
    "  oo######oo    ",
    " oo######oo     ",
    " o######oo      ",
    " oooooooo       ",
    "                ",
    "                ",
    "                ",
    "                ",
    "                "}, 2, 9},
  // 9.83 (as designed): the arrow with, at its right, up / down arrows and a dot between them (the value) ...
  {{"#                   ",
    "##                  ",
    "#o#                 ",
    "#oo#                ",
    "#ooo#               ",
    "#oooo#              ",
    "#ooooo#        #    ",
    "#oooooo#      #o#   ",
    "#ooooooo#    #ooo#  ",
    "#oooooooo#  ####### ",
    "#ooooooooo#         ",
    "#oooooo#####  ###   ",
    "#ooo#oo#     #ooo#  ",
    "#oo# #oo#    #ooo#  ",
    "#o#  #oo#    #ooo#  ",
    "##    #oo#    ###   ",
    "#     #oo#          ",
    "       #oo# ####### ",
    "       #oo#  #ooo#  ",
    "        ##    #o#   ",
    "               #    ",
    nullptr}, 0, 0},
  // ... and without the dot (the modulation depth)
  {{"#                   ",
    "##                  ",
    "#o#                 ",
    "#oo#                ",
    "#ooo#               ",
    "#oooo#              ",
    "#ooooo#        #    ",
    "#oooooo#      #o#   ",
    "#ooooooo#    #ooo#  ",
    "#oooooooo#  ####### ",
    "#ooooooooo#         ",
    "#oooooo#####        ",
    "#ooo#oo#            ",
    "#oo# #oo#           ",
    "#o#  #oo#           ",
    "##    #oo#          ",
    "#     #oo#          ",
    "       #oo# ####### ",
    "       #oo#  #ooo#  ",
    "        ##    #o#   ",
    "               #    ",
    nullptr}, 0, 0},
  // 9.88: the pattern grid's pencil with its plus (two colours: where a soft-edged pointer can't be shown)
  {{"                    ",
    " ###                ",
    " #####              ",
    " ##oo##             ",
    "  ##oo##            ",
    "   ##oo#            ",
    "    ##oo#           ",
    "     ##oo#          ",
    "      #ooo#         ",
    "       #ooo#        ",
    "        #oo##       ",
    "         ###        ",
    "    #     #         ",
    "    #               ",
    "    #               ",
    " #######            ",
    "    #               ",
    "    #               ",
    "    #               ",
    nullptr}, 2, 2},
};
// 9.88 (as designed): the pattern grid's pointer - a slim navy pencil, its tip (the hot spot) up at the left, light
// down its middle, and a small plus under it; 20 x 20, soft edges
static const u32 kGridPenPx[20 * 20] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0xA312193D, 0xD711183C, 0xBF12193C, 0x6C12193D, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x9F11193C, 0xFF12193C, 0xFF151C3F, 0xFF1F2647, 0x7012193D, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x8011193B, 0xFF161D40, 0xFF99A0B1, 0xFF7B8295, 0xFF212848, 0x7012193D, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x0C15153F, 0xC3131B3D, 0xFF555C76, 0xFFBCC3CF, 0xFF7B8295, 0xFF212848, 0x7012193D, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x0C15153F, 0xC3131B3D, 0xFF555C76, 0xFFC4CBD6, 0xFF7B8295, 0xFF212848, 0x6811183D, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x1419193F, 0xD7141B3D, 0xFF5A617A, 0xFFC4CBD6, 0xFF767D91, 0xFB1C2344, 0x5412183C, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x1815153F, 0xD7141B3D, 0xFF5D647D, 0xFFC0C7D3, 0xFF6B7287, 0xFB1C2344, 0x5412183C, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x1815153F, 0xD7171E41, 0xFF626982, 0xFFC0C7D3, 0xFF6B7287, 0xFB1C2344, 0x5412183C, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x1815153F, 0xD7171E41, 0xFF666D85, 0xFFC6CDD8, 0xFF6B7287, 0xFB1C2344, 0x5412183C, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x1815153F, 0xE3171E40, 0xFF697087, 0xFFC6CDD8, 0xFF39405C, 0xD312193C, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x2813193F, 0xE7171D40, 0xFF383F5D, 0xD711183C, 0x1815153F, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF12193C, 0x200F173F, 0x00000000, 0x00000000, 0x00000000, 0x2813193F, 0xBF12193C, 0x1815153F, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF12193C, 0x200F173F, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF12193C, 0x200F173F, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0xFF12193C, 0xFF12193C, 0xFF12193C, 0xFF12193C, 0xFF12193C, 0xFF12193C, 0xFF12193C, 0x200F173F, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x200F173F, 0x200F173F, 0x200F173F, 0xFF12193C, 0x3C11193F, 0x200F173F, 0x200F173F, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF12193C, 0x200F173F, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF12193C, 0x200F173F, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x200F173F, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000};
static const CursorArgb kGridPen = {20, 20, 2, 2, kGridPenPx};
const CursorArgb* CursorArgbOf(int c) { return c == CURSOR_GRIDPEN ? &kGridPen : nullptr; }
