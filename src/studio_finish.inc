// Surface samples from the Studio atlas. Keep light in screen space, independent
// of the dirty rect, and decorrelate the high-pass grain with a rotated sample.
static inline int StudioGrain(const signed char* tile, int x, int y) {
  int a = tile[(y & 255) * 256 + (x & 255)];
  int b = tile[(((4*y + 3*x) / 5) & 255) * 256 + (((4*x - 3*y) / 5) & 255)];
  return (a + b) / 2;
}

static inline u32 StudioTone(u32 c, int delta) {
  auto channel = [&](int sh) { return Clamp(int((c >> sh) & 255) + delta, 0, 255); };
  return (channel(16) << 16) | (channel(8) << 8) | channel(0);
}

static void StudioPanel(Canvas& cv, Rect r, u32 c) {
  const Rect q = cv.toPhys(r).intersect(cv.clip);
  if (q.w <= 0 || q.h <= 0) return;
  const float dx = 22.f / cv.w, dy = 20.f / cv.h;
  for (int y = q.y; y < q.b(); ++y) {
    u32* row = cv.px + y * cv.w;
    const float top = 17.f - y * dy;
    for (int x = q.x; x < q.r(); ++x) {
      int light = int(top - x * dx) + StudioGrain(kStudioABS, x, y);
      row[x] = StudioTone(c, light);
    }
  }
}

// Preserve the photographed key's edges on wide, short transport keys.
static int StudioSlice(float pos, float extent, float edge, int end) {
  if (pos < edge) return int(16 * pos / edge);
  if (extent - pos < edge) return end - int(16 * (extent - pos) / edge);
  return 16 + int((end - 32) * (pos - edge) / (extent - 2 * edge));
}

void Canvas::studioKey(Rect r, u32 c, bool pressed, bool rubber) {
  const Rect box = toPhys(r), q = box.intersect(clip);
  if (q.w <= 0 || q.h <= 0) return;
  const float edge = Min(Min(box.h, box.w) * .28f, sc * (rubber ? 6.f : 3.5f));
  const float drop = pressed ? Min(sc * 1.5f, edge * .45f) : 0.f;
  const float radius = Min(edge, (rubber ? 4.5f : 2.4f)*sc);
  const float inv = 1.f/sc;
  for (int y = q.y; y < q.b(); ++y) {
    float v = y - box.y + .5f;
    int sy = StudioSlice(Max(0.f,v-drop), box.h-drop, edge, 127);
    for (int x = q.x; x < q.r(); ++x) {
      float u = x - box.x + .5f;
      float left = Min(u, box.w-u), top = Min(v, box.h-v);
      float ax = Max(0.f,radius-left), ay = Max(0.f,radius-top);
      float dist = ax+ay > 0 ? radius-sqrtf(ax*ax+ay*ay) : Min(left,top);
      if (dist <= -.5f) continue;
      int sx = StudioSlice(u, box.w, edge, 122);
      int relief = kStudioKey[sy*128 + sx] - 170;
      u32 face;
      if (rubber) {
        // Soft silicone has a broad shoulder and a diffuse reflection.
        float d = (dist - drop) * inv;
        float bevel = Clamp((4.f-d)*.31f,0.f,1.f);
        float diffuse = 13.f - 9.f*u/box.w - 19.f*v/box.h;
        float sideLight = u < box.w*.5f ? 23.f : -31.f;
        float topLight = v < box.h*.5f ? 36.f : -48.f;
        float light = (ax+ay > 0) ? (sideLight*ax+topLight*ay)/(ax+ay) : 0.f;
        int grain = StudioGrain(kStudioRubber,x,y);
        face = StudioTone(c,int(diffuse + bevel*light) + grain/2 + relief/5);
      } else {
        face = StudioTone(c,relief);
      }
      if (dist < .9f*sc + drop) face = 0x39332D;
      plotRaw(x,y,0xFF000000u | face, Clamp(int((dist+.5f)*255),0,255));
    }
  }
}
