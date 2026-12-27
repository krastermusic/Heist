// Aftershock's main panel. The detailed editors share the same patch and targets.
namespace {
struct ASFinish {
  bool silver, hifi, studio, synthwave;
  u32 frame, panel, ink, light, stroke, body, mark, led, unlit, scope, trace;
  explicit ASFinish(int theme) {
    hifi = theme == THEME_HIFI;
    studio = theme == THEME_STUDIO;
    synthwave = theme == THEME_SYNTHWAVE;
    silver = theme == THEME_HEIST_DARK || theme == THEME_HEIST;
    frame = hifi ? MixColor(Col.bg, Col.knobTrack, .16f) : studio ? Col.toolbarBg : synthwave ? Col.bg : silver ? 0xff19191a : MixColor(Col.bg, 0xff08080a, .55f);
    panel = hifi || studio || synthwave ? Col.panel : silver ? 0xffefeff0 : Col.panel2;
    ink = hifi || studio || synthwave ? InkOn(panel) : silver ? 0xff252528 : IcOn(panel);
    light = MixColor(panel, 0xffffffff, silver ? .67f : hifi ? .45f : studio ? .38f : .07f);
    stroke = MixColor(panel, ink, .29f);
    body = hifi || studio || synthwave ? Col.knobBody : silver ? 0xff303033 : MixColor(Col.raised, 0xff101015, .68f);
    mark = hifi || studio || synthwave ? Col.inkDark : 0xfffafafa;
    led = hifi || studio || synthwave ? Col.accent : silver ? 0xff00a8df : Col.accent;
    unlit = hifi ? Col.textDim : silver ? body : MixColor(panel, ink, .43f);
    scope = hifi ? Col.engineBg : silver ? 0xff116487 : MixColor(Col.waveBg, 0xff080912, .72f);
    trace = hifi ? Col.accentHi : silver ? 0xff8ad9ff : MixColor(led, 0xffffffff, .44f);
  }
  void dial(Canvas& cv, int x, int y, int diameter, float v, float depth, bool hot, bool rings = true) const {
    const float r = diameter * .5f, a = -2.35f + v * 4.7f;
    if (rings) {
      cv.arc(x, y, r + 4, 1, -2.35f, 2.35f, stroke);
      cv.arc(x, y, r + 2, .8f, -2.35f, 2.35f, stroke);
      const float b = -2.35f + Clamp(v + depth, 0.f, 1.f) * 4.7f;
      if (depth != 0) cv.arc(x, y, r + 3.f, 2.6f, a, b, led);
      const float dx = sinf(b), dy = -cosf(b);
      const float tx = x + dx * (r + 4), ty = y + dy * (r + 4);
      cv.tri(tx - dy * 2, ty + dx * 2, tx + dy * 2, ty - dx * 2,
             tx - dx * 3, ty - dy * 3, depth || hot ? led : ink);
    }
    if (studio) {
      const int side = diameter + 8;
      cv.studioDial(Rect(x - side / 2, y - side / 2, side, side), v, hot ? led : 0xffae3926);
    } else if (hifi) {
      const int s = Max(18, diameter + 8);
      cv.sprite(Rect(x - s / 2, y - s / 2, s, s), kHifiKnobPx, 128, 128);
      const float dx = sinf(a), dy = -cosf(a), px = cosf(a), py = sinf(a);
      const float x0 = x + dx * r * .18f, y0 = y + dy * r * .18f;
      const float x1 = x + dx * (r - 2), y1 = y + dy * (r - 2);
      const float w0 = .6f, w1 = diameter >= 24 ? 1.8f : 1.3f;
      const float ax = x0 + px * w0, ay = y0 + py * w0, bx = x0 - px * w0, by = y0 - py * w0;
      const float cx1 = x1 + px * w1, cy1 = y1 + py * w1, dx1 = x1 - px * w1, dy1 = y1 - py * w1;
      cv.tri(ax, ay, bx, by, cx1, cy1, 0xff111111);
      cv.tri(cx1, cy1, bx, by, dx1, dy1, 0xff111111);
    } else {
      cv.circle(x + 1, y + 2, r + 1, 0x30000000);
      cv.circle(x + .5f, y + 1, r, 0x62000000);
      cv.circle(x, y, r, hot ? led : MixColor(body, mark, .34f));
      cv.circle(x, y + .5f, r - .65f, MixColor(body, 0xff000000, .35f));
      cv.circle(x, y - .3f, r - 1, body);
      cv.arc(x, y, r - 1.4f, .8f, -1.35f, .65f, 0x30ffffff);
      cv.line(x + sinf(a) * r * .43f, y - cosf(a) * r * .43f,
              x + sinf(a) * (r - 1), y - cosf(a) * (r - 1), 1.8f, rings ? mark : led);
    }
  }
  void fader(Canvas& cv, Rect r, float v, float depth, bool hot) const {
    const int cx = r.x + r.w / 2, y = r.b() - 6 - (int)lroundf(v * (r.h - 12));
    cv.line(cx, r.y + 5, cx, r.b() - 5, 2, MixColor(panel, ink, .68f));
    cv.line(cx + 1.5f, r.y + 5, cx + 1.5f, r.b() - 5, 1, light);
    if (depth) {
      const float end = r.b() - 6 - Clamp(v + depth, 0.f, 1.f) * (r.h - 12);
      cv.line(cx - 3, y, cx - 3, end, 2, led);
    }
    if (studio) {
      const int w = Min(32, Max(20, r.w - 4));
      cv.studioKey(Rect(cx - w / 2, y - 7, w, 14), hot ? led : body, false, false);
    } else if (hifi) {
      const int w = Min(32, Max(20, r.w - 4));
      cv.sprite(Rect(cx - w / 2, y - 7, w, 14), kHifiFaderPx, 128, 64);
      if (hot) cv.hline(cx - w / 4, cx + w / 4, y, led);
    } else {
      const int w = Min(12, (r.w - 6) / 2);
      Rect cap(cx - w, y - 5, 2 * w, 10);
      cv.rrect(cap.x + 1, cap.y + 3, cap.w + 1, cap.h, 2, 0x50000000);
      cv.rrect(cap, 1.5f, hot ? led : silver ? 0xff161619 : stroke);
      cv.fill(cap.inset(1), body);
      cv.hline(cap.x + 1, cap.r() - 1, y - 4, MixColor(body, mark, .28f));
      cv.hline(cap.x + 1, cap.r() - 1, y, 0xff111113);
      cv.hline(cap.x + 1, cap.r() - 1, y + 1, hot ? led : MixColor(body, mark, silver ? .46f : .76f));
    }
  }
};
}

void App::drawAftershockFace(Rect face, PercPatch& patch, int padIndex, bool locked) {
  // The legacy light palette remaps arbitrary RGB gradients. The silver
  // face already supplies its final colours, including its highlights.
  struct FaceColours {
    int saved = gStyleOn;
    FaceColours() { if (StyleLight()) gStyleOn = 0; }
    ~FaceColours() { gStyleOn = saved; }
  } colours;
  const ASFinish style(settings.theme);
  if (percVizEngine != p->cur || percVizPad != padIndex) {
    percVizEngine = p->cur; percVizPad = padIndex; percVizParam = PS_SHAPE;
  }

  const int gap = 3, head = 17, labelH = 13;
  const int stripH = 34, half = (face.h - stripH - gap) / 2;
  const int split = face.y + half + gap, bottom = face.b() - stripH;
  if (style.hifi) cv.metal(face, style.frame);
  else cv.fill(face, style.frame);
  if (style.synthwave) cv.hline(face.x + 8, face.r() - 8, face.y + 2, Col.accent);
  // One common coordinate grid keeps the screen, rows and dividers aligned.
  auto X = [&](int n) { return face.x + (face.w + gap) * n / 2100; };
  auto panel = [&](int l, int r, int y, int h, const char* title, int detail = -1, int reserve = 0) {
    Rect b(X(l), y, X(r) - X(l) - gap, h);
    cv.rrect(b, 5, style.stroke);
    cv.rrect(b.inset(1), 4, style.panel);
    if (Col.hifi) cv.metal(b.inset(2), style.panel);
    else if (style.synthwave) cv.fill(b.inset(2), style.panel);
    else if (!style.studio) for (int j = 0; j < h - 4; ++j) {
      int edge = j == 0 || j == h - 5 ? 2 : 1;
      cv.hline(b.x + edge, b.r() - edge, y + 2 + j,
               MixColor(style.light, MixColor(style.panel, 0xff000000, .045f), j / float(h - 4)));
    }
    Rect titleBox(b.x + 5, y + 1, b.w - 9 - reserve, head - 1);
    const bool hot = detail >= 0 && ui.mouseIn(titleBox);
    if (hot) {
      hint = Str::fmt("Open %s controls and graph", title);
      if (in.pressed[0]) { percDetail = detail; in.pressed[0] = false; }
    }
    cv.textBox(cv.textWidth(FONT_BOLD, title) <= titleBox.w ? FONT_BOLD : FONT_TAB,
               titleBox, title, hot ? style.led : style.ink);
    cv.hline(b.x + 5, b.r() - 5, y + head, style.stroke);
    return Rect(b.x + 2, y + head + 1, b.w - 4, b.h - head - 4);
  };
  auto cell = [](Rect b, int i, int nx, int j = 0, int ny = 1) {
    int x = i * b.w / nx, y = j * b.h / ny;
    return Rect(b.x + x, b.y + y, (i + 1) * b.w / nx - x, (j + 1) * b.h / ny - y);
  };
  auto text = [&](Rect r, const char* s) {
    cv.textBox(FONT_CAP, r, s, style.ink, ALIGN_CENTER);
  };
  // Editing stays in normalised travel, including logarithmic time and frequency.
  auto edit = [&](u32 id, Rect hit, float& value, float def, int steps, bool slider) {
    const bool hot = ui.mouseIn(hit);
    if (hot) ui.hot = id;
    const float old = value;
    if (hot && in.dbl) { value = def; ui.active = 0; }
    else if (hot && in.pressed[0]) {
      if (slider && !in.shift && fabsf(hit.b() - 6 - value * (hit.h - 12) - in.my) > 6)
        value = Clamp((hit.b() - 6 - in.my) / float(Max(1, hit.h - 12)), 0.f, 1.f);
      ui.dragStart(id, in.my, value);
      if (!slider) ui.relId = id;
    }
    if (ui.active == id) {
      if (in.down[0]) value = ui.dragN(value, in.my, slider ? hit.h - 12 : 0, true, slider);
      else ui.active = 0;
    }
    if (hot && in.wheel && ui.active != id)
      value = Clamp(value + (steps ? (in.wheel > 0 ? 1.f : -1.f) / steps :
                    in.wheel * (in.shift ? .0015f : .00667f)), 0.f, 1.f);
    return value != old;
  };
  const int source = modSel == MS_NONE ? percSource : kPercTransMod + modSel;
  auto routed = [&](int source) {
    for (int k = 0; k < PercPatch::kRoutes; ++k) {
      int src, dst; float amount;
      if (patch.routeAt(k, src, dst, amount) && src == source) return true;
    }
    return false;
  };
  auto target = [&](int param, Rect hit) {
    if (!locked && ui.mouseIn(hit) && (in.pressed[0] || in.wheel)) percVizParam = param;

    const auto& d = kPercParams[param];
    const u32 id = HashId("perc.face.control", param);
    ModT t;
    t.percussion = &patch; t.dst = param;
    if (!locked && p->learnOn && source < 0)
      learnSpot(hit, Plugin::PercTargetId(p->cur, padIndex, param), d.name, 0, 1);
    if (!locked) tContext(hit, t);
    if (source < 0) return 0.f;
    float depth = patch.depth(source, param);
    if (!locked && modSel != MS_NONE) {
      if (tDrag(id, hit, t)) ui.hot = id;
      depth = patch.depth(source, param);
    } else if (!locked) {
      float v = .5f * (depth + 1.f);
      if (edit(HashId("perc.face.depth", param), hit, v, .5f, 0, false)) {
        patch.setRoute(source, param, v * 2 - 1);
        depth = patch.depth(source, param);
        if (!depth && fabsf(v - .5f) > .001f) p->setStatus("All Aftershock modulation slots are in use");
      }
    }
    if (ui.mouseIn(hit)) {
      hint = Str::fmt("%s / %s -> %s  %+.0f%%", modSel ? "Htransmod" : "AStransmod",
                      modSel ? srcTipName(modSel) : PercLocalSourceName(source), d.name, depth * 100);
      cursor = CURSOR_MODDEPTH;
    }
    return depth;
  };
  static const char* const drives[] = {"Off", "Diode", "OTA", "Op-amp", "Half", "Fold", "Clip", "Biased"};
  static const char* const waves[] = {"Sine", "Triangle", "Rise", "Fall", "Square"};
  const bool imported = patch.get(PS_TREMOR_FADERS) != 0;
  auto control = [&](Rect tile, int param, const char* caption, bool slider = false, bool plain = false) {
    const auto& d = kPercParams[param];
    Rect hit(tile.x + 1, tile.y, tile.w - 2, tile.h - labelH);
    const int cx = hit.x + hit.w / 2, cy = hit.y + hit.h / 2;
    const int diameter = Clamp(Min(hit.w, hit.h) - (plain ? 6 : 9), 15, plain ? 26 : 30);
    const u32 id = HashId("perc.face.control", param);
    const float depth = target(param, hit);
    float v = patch.toUnit(param, patch.get(param));
    const bool hot = ui.mouseIn(hit) || ui.active == id;
    if (!locked && source < 0 && edit(id, hit, v, patch.toUnit(param, d.initial), imported && (param == PS_PRE_MODE || param == PS_POST_MODE) ? 6 : d.option ? int(d.hi - d.lo) : 0, slider)) {
      float next = patch.fromUnit(param, v);
      if (param == PS_PITCH && percPitchSnap[p->cur][padIndex]) next = roundf(next);
      patch.set(param, next);
      if (imported && (param == PS_PRE_MODE || param == PS_POST_MODE))
        patch.set(param == PS_PRE_MODE ? PS_PRE_BYPASS : PS_POST_BYPASS, 0);
      v = patch.toUnit(param, patch.get(param));
    }
    if (slider) style.fader(cv, hit, v, depth, hot);
    else style.dial(cv, cx, cy, diameter, v, depth, hot, !plain || source >= 0);
    const Rect label(tile.x, tile.b() - labelH, tile.w, labelH);
    text(label, caption);
    // Keep direct named choices alongside the rotary selectors.
    if (d.option && source < 0 && !locked) {
      static const char* const models[] = {"Clean", "Fat"};
      static const char* const repeats[] = {"0","1","2","3","4","5","6","7","8","9","10","11","12"};
      const char* const* names = param == PS_MODEL ? models : param == PS_REPEATS ? repeats :
        param == PS_PRE_MODE || param == PS_POST_MODE ? drives : waves;
      const u32 menu = HashId("perc.face.choices", param);
      if (ui.mouseIn(label)) {
        cv.hline(label.x + 5, label.r() - 5, label.b() - 1, style.led);
        hint = Str::fmt("%s / %s. Click to choose.", d.name, names[int(patch.get(param))]);
        if (in.pressed[0]) ui.openMenu(menu, label.x, label.b(), names, (int)d.hi + 1);
      }
      const int picked = ui.menuResult(menu);
      if (picked >= 0) {
        if (imported && (param == PS_PRE_MODE || param == PS_POST_MODE)) {
          patch.set(param == PS_PRE_MODE ? PS_PRE_BYPASS : PS_POST_BYPASS, picked == 0);
          if (picked) patch.set(param, picked);
        } else patch.set(param, picked);
      }
    }
    if (hot && source < 0 && !p->learnOn) {
      percSliderParam = &d;
      percSliderImported = imported;
      percSliderSync = (param == PS_LFO1_RATE && patch.get(PS_LFO1_SYNC)) ||
                       (param == PS_LFO2_RATE && patch.get(PS_LFO2_SYNC)) ||
                       (param == PS_SH_RATE && patch.get(PS_SH_SYNC));
      char value[48]; FormatPercSlider(v, value);
      const int i = int(patch.get(param));
      const char* name = param == PS_MODEL ? (i ? "Fat" : "Clean") : param == PS_PRE_MODE || param == PS_POST_MODE ? drives[i] : value;
      hint = Str::fmt("%s  %s", d.name, name);
      if (ui.active == id) tipNow = true;
    }
  };
  auto option = [&](Rect r, int param, const char* const* names, const char* label, int modes = 0) {
    const u32 id = HashId("perc.face.select", param);
    const float depth = target(param, r);
    if (ui.mouseIn(r) && source < 0) {
      hint = kPercParams[param].name;
      if (!locked && in.pressed[0]) ui.openMenu(id, r.x, r.b(), names, modes ? modes : param == PS_SPECTRUM ? 2 : (int)kPercParams[param].hi + 1);
    }
    const int choice = ui.menuResult(id);
    if (choice >= 0 && !locked && source < 0) patch.set(param, modes ? float(choice) / (modes - 1) : param == PS_SPECTRUM && choice == 1 ? PS_OVERTONES : choice);
    text(param == PS_SPECTRUM ? Rect(r.x + 20, r.y, r.w - 22, r.h) : r, label);
    if (depth || ui.mouseIn(r)) cv.hline(r.x + 3, r.r() - 3, r.b() - 1, style.led);
  };
  auto toggle = [&](Rect r, int param, bool power, int memory) {
    const bool bypass = param == PS_PRE_BYPASS || param == PS_POST_BYPASS;
    const int v = bypass ? int(!patch.get(param)) : int(patch.get(param));
    auto& previous = percLastMode[p->cur][padIndex][memory];
    if (power && v && !bypass) previous = v;
    const float depth = power ? 0.f : target(param, r);
    if (ui.mouseIn(r) && (source < 0 || power)) {
      hint = Str::fmt("%s  %s", bypass ? (param == PS_PRE_BYPASS ? "Pre drive" : "Post drive") : kPercParams[param].name, v ? "On" : "Bypassed");
      if (!locked && in.pressed[0]) patch.set(param, bypass ? v : v ? 0 : power && previous ? previous : 1);
    }
    const u32 color = v || depth ? style.led : MixColor(style.ink, style.panel, .38f);
    int x = r.x + r.w / 2, y = r.y + r.h / 2;
    if (power) {
      if (ui.mouseIn(r)) cv.circle(x, y, 8.3f, style.ink);
      cv.circle(x, y, 7.5f, v ? style.led : style.stroke);
      cv.circle(x, y, 6.3f, v ? MixColor(style.led, style.panel, .18f) : style.panel);
      DrawIcon(&cv, ICON_POWER, x - 6, y - 6, 12, v ? InkOn(style.led) : color);
    }
    else {
      cv.line(x + 2, y - 5, x + 2, y + 3, 1.4f, color);
      cv.line(x + 2, y - 5, x + 6, y - 4, 2, color);
      cv.circle(x, y + 3, 2.6f, color);
    }
  };
  Rect ramp = panel(0, 145, face.y, half, "RAMP");
  control(cell(ramp, 0, 1, 0, 3), PS_REPEATS, "RPTS", false, true);
  control(cell(ramp, 0, 1, 1, 3), PS_INTERVAL, "RATE", false, true);
  Rect osc = panel(145, 436, face.y, half, "OSCILLATOR", 6);
  const Rect pitchCell = cell(osc, 0, 2, 0, 3);
  control(pitchCell, PS_PITCH, "");
  const Rect pitchLabel(pitchCell.x + 1, pitchCell.b() - labelH, pitchCell.w - 24, labelH);
  text(pitchLabel, "PITCH");
  const Rect snap(pitchCell.r() - 22, pitchCell.b() - labelH, 20, labelH - 1);
  bool& snapped = percPitchSnap[p->cur][padIndex];
  if (!locked && ui.mouseIn(snap) && in.pressed[0]) {
    snapped = !snapped;
    if (snapped) patch.set(PS_PITCH, roundf(patch.get(PS_PITCH)));
  }
  cv.rrect(snap, 2, snapped ? style.led : style.unlit);
  cv.textBox(FONT_CAP, snap, "ST", snapped ? InkOn(style.led) : style.ink, ALIGN_CENTER);
  if (ui.mouseIn(snap)) hint = snapped ? "Semitone snap on" : "Semitone snap off";
  control(cell(osc, 1, 2, 0, 3), PS_SHAPE, "SHAPE");
  control(cell(osc, 0, 2, 1, 3), PS_FM, "FM");
  control(cell(osc, 1, 2, 1, 3), PS_FINE, "FINE");
  control(cell(osc, 0, 2, 2, 3), PS_WIDTH, "PWM");
  control(cell(osc, 1, 2, 2, 3), PS_SYNC, "SYNC");
  Rect harm = panel(436, 726, face.y, half, "HARMONICS", 7);
  const bool spectrum = int(patch.get(PS_SPECTRUM)) != PS_MEMBRANE;
  const Rect mode = cell(harm, 0, 1, 0, 3);
  const Rect switchHit(mode.x + 7, mode.y + (mode.h - 18) / 2, 26, 18);
  const float spectrumDepth = target(PS_SPECTRUM, switchHit);
  if (!locked && source < 0 && ui.mouseIn(switchHit) && in.pressed[0])
    patch.set(PS_SPECTRUM, spectrum ? PS_MEMBRANE : PS_OVERTONES);
  if (ui.mouseIn(switchHit)) hint = "Harmonic mode: membrane / harmonic";
  const Rect switchFace(switchHit.x + 3, switchHit.y + 5, 20, 8);
  cv.rrect(switchFace, 2, spectrum || spectrumDepth ? style.led : style.unlit);
  text(Rect(switchHit.r() + 4, mode.y, mode.r() - switchHit.r() - 6, mode.h),
       spectrum ? "HARMONIC" : "MEMBRANE");
  control(cell(harm, 0, 2, 1, 3), PS_PEAK_PART, "PEAK");
  control(cell(harm, 1, 2, 1, 3), PS_SPACE, "STRETCH");
  control(cell(harm, 0, 2, 2, 3), PS_ROLL, "ROLL");
  control(cell(harm, 1, 2, 2, 3), PS_DAMP, "TILT");
  Rect noise = panel(726, 873, face.y, half, "NOISE");
  const int rows = imported ? 3 : 4;
  control(cell(noise, 0, 1, 0, rows), PS_NOISE_TONE, "TONE");
  if (!imported) control(cell(noise, 0, 1, 1, rows), PS_NOISE_BW, "WIDTH");
  control(cell(noise, 0, 1, rows - 2, rows), PS_NOISE_PEAK, "PEAK");
  control(cell(noise, 0, 1, rows - 1, rows), PS_STEREO, "STEREO");

  const int mixerH = (half - head - 4) / 3 + head + 23;
  Rect mixer = panel(873, 1370, face.y, mixerH, "MIXER");
  Rect levels(mixer.x, mixer.y, mixer.w * 3 / 4, mixer.h - 18);
  control(cell(levels, 0, 3), PS_CLOUD, "OSC");
  control(cell(levels, 1, 3), PS_NOISE, "NOISE");
  control(cell(levels, 2, 3), PS_SUB, "SUB");
  Rect oct(levels.r(), levels.y, mixer.r() - levels.r(), levels.h);
  float octDepth = target(PS_SUB_OCT, oct);
  for (int i = 0; i < 3; ++i) {
    Rect b = cell(oct, 0, 1, i, 3);
    const bool current = int(patch.get(PS_SUB_OCT)) == i + 1;
    const int yy = b.y + b.h / 2;
    if (ui.mouseIn(b) && source < 0) {
      hint = Str::fmt("Sub oscillator  -%d oct", i + 1);
      if (!locked && in.pressed[0]) patch.set(PS_SUB_OCT, i + 1);
    }
    if (current) cv.rrect(Rect(b.x + 4, yy - 6, 24, 12), 3, WithA(style.led, 45));
    cv.rrect(Rect(b.x + 6, yy - 4, 20, 8), 2, current || ui.mouseIn(b) || octDepth ? style.led : style.unlit);
    text(Rect(b.x + 27, b.y, b.w - 27, b.h), Str::fmt("-%d", i + 1).c());
  }
  Rect setup(levels.x + 3, levels.b(), levels.w - 5, 18);
  cv.rrect(Rect(setup.x + 3, setup.y + 5, 17, 8), 2, ui.mouseIn(setup) ? style.led : style.unlit);
  cv.textBox(FONT_CAP, Rect(setup.x + 25, setup.y, setup.w - 25, 18), "SHOW SETUP", style.ink);
  // Reserved faceplate space. Individual partial editing is not part of Aftershock.

  text(Rect(oct.x - 6, setup.y, oct.w + 6, 18), "SUB OCT");
  Rect scope(mixer.x + 3, face.y + mixerH + 6, mixer.w - 6, half - mixerH - 10);
  cv.frame(scope.inset(-2), style.stroke);
  for (int x = 0; x < scope.w; ++x)
    cv.vline(scope.x + x, scope.y, scope.b(), MixColor(MixColor(style.scope, 0xff081426, .38f),
             MixColor(style.scope, style.led, .57f), float(x) / scope.w));
  for (int i : {1, 3}) cv.hline(scope.x + 4, scope.r() - 4, scope.y + scope.h * i / 4, WithA(style.trace, 72));
  // The selected control chooses the plot. The audio thread supplies evaluated
  // parameters, never audio samples. Edits fall back to the current base value.
  const auto& monitor = p->E().percussionMonitor;
  auto V = [&](int i) { return monitor.visualValue(padIndex, i, patch); };
  const int selected = percVizParam;
  const bool harmonics = selected >= PS_SPECTRUM && selected <= PS_DAMP;
  const bool noisePlot = selected >= PS_NOISE_TONE && selected <= PS_STEREO || selected == PS_NOISE_PEAK;
  const bool envPlot = selected >= PS_AMP_A && selected <= PS_SLOW_V;
  const bool lfoPlot = selected >= PS_LFO1_RATE && selected <= PS_LFO2_UNI;
  const bool shPlot = selected >= PS_SH_RATE && selected <= PS_SH_SYNC;
  const bool filterPlot = selected >= PS_FILTER && selected <= PS_FILTER_DRIVE;
  const bool oscPlot = selected <= PS_PHASE;
  const char* plotName = harmonics ? "HARMONICS" : noisePlot ? "NOISE" : envPlot ? "ENVELOPE" :
      lfoPlot ? "LFO" : shPlot ? "S+H" : filterPlot ? "FILTER" : oscPlot ? "OSCILLATOR" : "MIXER";
  const int left = scope.x + 5, right = scope.r() - 5;
  const int top = scope.y + Min(15, scope.h / 4), bottomY = scope.b() - 4;
  const float height = Max(1, bottomY - top);
  cv.textBox(FONT_CAP, Rect(left, scope.y, right - left, top - scope.y), plotName, style.trace);
  if (harmonics) {
    float ratios[8], weights[8], damping[8];
    PercSpectrum((int)V(PS_SPECTRUM), V(PS_PEAK_PART), V(PS_ROLL), V(PS_SPACE), V(PS_DAMP), ratios, weights, damping);
    float peak = 1.e-6f;
    for (float w : weights) peak = Max(peak, w);
    for (int i = 0; i < 8; ++i) {
      const int x = left + i * (right-left)/8, w = Max(1, (right-left)/8-4);
      const int h = (int)(height * weights[i]/peak);
      cv.fill(Rect(x+2, bottomY-h, w, h), style.trace);
    }
  } else if (envPlot || lfoPlot || shPlot || oscPlot) {
    const int first = envPlot ? PS_AMP_A + ((selected - PS_AMP_A)/5)*5 :
                      lfoPlot ? (selected < PS_LFO2_RATE ? PS_LFO1_RATE : PS_LFO2_RATE) : 0;
    const float a = envPlot ? V(first) : 0, h = envPlot ? V(first+1) : 0, d = envPlot ? V(first+2) : 0;
    const float span = Max(.001f, (a+h+d)*1.12f);
    unsigned seed = 1987;
    float steps[9] = {};
    for (float& step : steps) { seed = seed*1664525u+1013904223u; step = ((seed >> 8)&65535)/65535.f; }
    auto Y = [&](float t) {
      float y;
      if (envPlot) y = (imported ? PercTremorEnvelope : PercEnvelope)(t*span, a, h, d, V(first+3));
      else if (lfoPlot) y = .5f + .5f * (imported ? PercImportedLfoShape : PercLfoShape)(2*t + V(first+2), V(first+1));
      else if (shPlot) {
        const float u = Min(t*8, 7.999f); const int k = (int)u;
        const float blend = powf(u-k, 1 + 4*V(PS_SH_SLEW));
        y = steps[k] + (steps[k+1] - steps[k])*blend;
      } else y = .5f + .5f * PercOscillatorShape(V(PS_PHASE)+t, V(PS_SHAPE), V(PS_WIDTH), imported);
      return bottomY - Clamp(y, 0.f, 1.f)*height;
    };
    float y = Y(0);
    for (int i = 1; i <= 120; ++i) {
      const float yy = Y(i/120.f);
      cv.line(left + (right-left)*(i-1)/120.f, y, left + (right-left)*i/120.f, yy, 1.8f, style.trace);
      y = yy;
    }
  } else {
    // Parameter bars for signal levels and filter controls.
    const int ids[] = {PS_CLOUD, PS_NOISE, PS_SUB, PS_LEVEL};
    const int filterIds[] = {PS_CUTOFF, PS_RESO, PS_FILTER_DRIVE};
    const int noiseIds[] = {PS_NOISE_TONE, PS_NOISE_PEAK, PS_STEREO};
    const int* list = filterPlot ? filterIds : noisePlot ? noiseIds : ids;
    const int count = filterPlot || noisePlot ? 3 : 4;
    for (int i = 0; i < count; ++i) {
      const float v = Clamp(patch.toUnit(list[i], V(list[i])), 0.f, 1.f);
      const int x = left + i*(right-left)/count, w = Max(1, (right-left)/count-5), h = (int)(height*v);
      cv.fill(Rect(x, bottomY-h, w, h), style.trace);
    }
  }
  if (ui.mouseIn(scope)) {
    hint = Str::fmt("%s visualizer", plotName);
    if (in.pressed[0]) percDetail = harmonics ? 7 : envPlot ? (selected-PS_AMP_A)/5 :
      lfoPlot ? (selected < PS_LFO2_RATE ? 3 : 4) : shPlot ? 5 : 6;
  }

  auto drive = [&](int l, int r, const char* title, int param, int memory) {
    Rect b = panel(l, r, face.y, half, title, -1, 16);
    const int power = imported ? (param == PS_PRE_MODE ? PS_PRE_BYPASS : PS_POST_BYPASS) : param;
    toggle(Rect(b.r() - 16, face.y, 17, head), power, true, memory);
    control(cell(b, 0, 1, 0, 3), param, "MODE");
    control(Rect(b.x + 5, b.y + b.h / 3 + 3, b.w - 10, b.h - b.h / 3 - 3), param + 1, "DRIVE", true);
  };
  drive(1370, 1517, "PRE", PS_PRE_MODE, 0);
  Rect filter = panel(1517, 1807, face.y, half, "FILTER", -1, 64);
  static const char* const types[] = {"Bypass", "LP12", "LP24", "HP12", "HP24", "BP", "Notch", "Peak", "LP+BP", "HP+BP"};
  const int type = int(patch.get(PS_FILTER));
  const Rect response(filter.r() - 63, face.y, 44, head);
  if (imported) {
    static const char* const cleanTaps[] = {"LP12","LP24","BP1","BP2","HP12","HP24","In","C08","C09","C10","C11",
        "C12","C13","C14","C15","C16","C17","C18","C19","C20","C21","C22"};
    static const char* const fatTaps[] = {"LP12","LP24","HP12","HP24","BP1","BP2","L+H","L+H2","L-H","L-H2"};
    const bool fat = patch.get(PS_MODEL) != 0;
    const int count = fat ? 10 : 22;
    const auto names = fat ? fatTaps : cleanTaps;
    const int idx = Clamp((int)lroundf(patch.get(PS_TREMOR_FILTER_MODE) * (count - 1)), 0, count - 1);
    option(response, PS_TREMOR_FILTER_MODE, names, names[idx], count);
  } else option(response, PS_FILTER, types, types[type]);
  toggle(Rect(filter.r() - 17, face.y, 18, head), PS_FILTER, true, 1);
  control(cell(filter, 0, 2, 0, 3), PS_CUTOFF, "CUT");
  control(cell(filter, 1, 2, 0, 3), PS_RESO, "REZ");
  control(cell(filter, 0, 2, 1, 3), PS_FILTER_DRIVE, "GAIN");
  control(cell(filter, 1, 2, 1, 3), PS_MODEL, "MODE");
  Rect clean(filter.x + 8, filter.b() - 24, filter.w - 16, 21);
  const bool isClean = !patch.get(PS_MODEL);
  cv.rrect(Rect(clean.x + 12, clean.y + 7, 18, 8), 2, isClean ? style.led : style.unlit);
  text(Rect(clean.x + 30, clean.y, clean.w - 34, 21), "CLEAN");
  if (ui.mouseIn(clean)) {
    hint = "Filter model: Clean / Fat";
    if (!locked && source < 0 && in.pressed[0]) patch.set(PS_MODEL, isClean ? 1 : 0);
  }
  drive(1807, 1954, "POST", PS_POST_MODE, 2);
  Rect out = panel(1954, 2100, face.y, half, "OUT", -1, 25);
  const Rect phase(out.r() - 23, face.y + 1, 20, head - 2);
  const bool phaseOn = patch.get(PS_AS_INVERT) >= .5f;
  const bool phaseHot = ui.mouseIn(phase);
  const u32 phaseFace = phaseOn ? style.led : phaseHot ? style.light : style.panel;
  cv.rrect(phase, 3, phaseFace);
  cv.textBox(FONT_BOLD, phase, "\xC3\x98", phaseOn ? InkOn(phaseFace) : style.ink, ALIGN_CENTER);
  if (phaseHot) {
    hint = Str::fmt("Aftershock phase invert: %s", phaseOn ? "On" : "Off");
    if (!locked && in.pressed[0]) { patch.set(PS_AS_INVERT, phaseOn ? 0.f : 1.f); in.pressed[0] = false; }
  }
  control(cell(out, 0, 1, 0, 3), PS_PAN, "PAN");
  control(Rect(out.x + 5, out.y + out.h / 3 + 3, out.w - 10, out.h - out.h / 3 - 3), PS_LEVEL, "LEVEL", true);

  const int lower = bottom - split;
  for (int i = 0; i < 2; ++i) {
    const int first = i ? PS_LFO2_RATE : PS_LFO1_RATE;
    Rect lfo = panel(i ? 364 : 0, i ? 726 : 364, split, lower, i ? "LFO 2" : "LFO 1", i + 3, 21);
    toggle(Rect(lfo.r() - 19, split, 19, head), first + 3, false, 0);
    Rect row(lfo.x, lfo.y + Max(2, (lfo.h - 92) / 2), lfo.w, Min(65, lfo.h - 28));
    control(cell(row, 0, 3), first, "RATE");
    control(cell(row, 1, 3), first + 1, "ASYM");
    control(cell(row, 2, 3), first + 2, "PHASE", false, true);
    for (int j = 0; j < 2; ++j) {
      const int param = first + 4 + j;
      Rect sw = cell(Rect(lfo.x + 3, lfo.b() - 24, lfo.w - 6, 21), j, 2);
      const float depth = target(param, sw);
      if (ui.mouseIn(sw) && source < 0) {
        hint = kPercParams[param].name;
        if (!locked && in.pressed[0]) patch.set(param, !patch.get(param));
      }
      cv.rrect(Rect(sw.x + 2, sw.y + 7, 14, 7), 2, patch.get(param) || depth ? style.led : style.unlit);
      text(Rect(sw.x + 17, sw.y, sw.w - 17, sw.h), j ? "UNI" : "FREE");
    }
  }
  Rect sh = panel(726, 873, split, lower, "S+H", 5, 17);
  toggle(Rect(sh.r() - 17, split, 17, head), PS_SH_SYNC, false, 0);
  control(cell(sh, 0, 1, 0, 2), PS_SH_RATE, "RATE");
  control(cell(sh, 0, 1, 1, 2), PS_SH_SLEW, "SLEW");
  auto envelope = [&](int l, int r, const char* title, int first, int detail) {
    Rect b = panel(l, r, split, lower, title, detail);
    const char* labels[] = {"ATK", "HLD", "DCY", "CRV"};
    for (int j = 0; j < 4; ++j) control(cell(b.inset(1, 3), j, 4), first + j, labels[j], true);
  };
  envelope(873, 1198, "FAST ENV", PS_FAST_A, 1);
  envelope(1198, 1524, "SLOW ENV", PS_SLOW_A, 2);
  envelope(1524, 1847, "AMP ENV", PS_AMP_A, 0);
  Rect macros = panel(1847, 2100, split, lower, "MACRO");
  for (int i = 0; i < 4; ++i) {
    Rect r = cell(macros, 0, 1, i, 4);
    const u32 id = HashId("perc.as.macro", i);
    const int param = PS_AS_MACRO1 + i;
    const char* names[] = {"C1", "C2", "FxC", "SxC"};
    float v = patch.get(param);
    // Aftershock macros stay directly editable while another modulation source is selected.
    if (!locked && edit(id, r, v, .5f, 0, false)) patch.set(param, v);
    style.dial(cv, r.x + 17, r.y + r.h / 2, Min(25, r.h - 6), v, 0, ui.mouseIn(r), false);
    cv.textBox(FONT_SMALL, Rect(r.x + 34, r.y, r.w - 37, r.h), names[i], style.ink);
    if (ui.mouseIn(r)) hint = Str::fmt("Aftershock %s  %.0f%%", names[i], v * 100);
  }

  // Local source IDs stay in the patch. The global strip and selector use MS_*.
  const int pitch = (face.w - 48) / (PS_SOURCES + 2);
  const int start = face.r() - pitch * (PS_SOURCES + 2);
  auto sourceButton = [&](Rect r, const char* name, int src) {
    const bool on = modSel == MS_NONE && percSource == src;
    const bool hot = ui.mouseIn(r);
    const u32 bg = on ? style.led : hot ? style.light : MixColor(style.panel, style.frame, .12f);
    cv.rrect(r, 2, bg);
    cv.hline(r.x + 2, r.r() - 2, r.y + 1, WithA(0xffffffff, 95));
    cv.textBox(FONT_TAB, r, name, on ? InkOn(bg) : style.ink, ALIGN_CENTER);
    if (src >= 0 && routed(src)) cv.fill(Rect(r.x + 3, r.b() - 3, r.w - 6, 2), on ? InkOn(bg) : style.led);
    if (hot) {
      hint = src < 0 ? "Return to base values" : PercGlfoSource(src) ? "Select GLFO, then drag a control to set depth. Double-click to edit." : Str::fmt("AStransmod / %s. Select, then drag a control to set depth.", PercLocalSourceName(src)).c();
      if (PercGlfoSource(src) && in.dbl) { percDetail = 9 + src - kPercGlfo1; firstFrame = true; return; }
      if (in.pressed[0]) { modSel = MS_NONE; percSource = on ? -1 : src; firstFrame = true; }
    }
  };
  const char* labels[] = {"AMP","FAST","SLOW","VEL","RND","LFO 1","LFO 2","A*V","F*V","S*V","RMP","S+H","NOTE","STEP","M 1","M 2","M 3","M 4"};
  const int ids[] = {PS_SRC_AMP,PS_SRC_FAST,PS_SRC_SLOW,PS_SRC_VEL,PS_SRC_RANDOM,PS_SRC_LFO1,PS_SRC_LFO2,
                     PS_SRC_AMPVEL,PS_SRC_FASTVEL,PS_SRC_SLOWVEL,PS_SRC_RAMP,PS_SRC_SH,PS_SRC_NOTE,PS_SRC_STEP,
                     PS_SRC_MACRO1,PS_SRC_MACRO2,PS_SRC_MACRO3,PS_SRC_MACRO4};
  static_assert(sizeof(ids) / sizeof(*ids) == PS_SOURCES, "Keep every internal source reachable");
  cv.textBox(FONT_TAB, Rect(start, bottom, pitch * 14, 15), "AStransmod   /   VOICE MODULATION SOURCES", 0xfff4f4f5);
  const Rect macroHeader(start + pitch * 14 + 4, bottom, pitch * 4 - 4, 15);
  cv.textBox(FONT_TAB, macroHeader, patch.get(PS_TREMOR_FADERS) ? "CONTROLS / GRAPHS" : "MACRO SOURCES", 0xfff4f4f5);
  if (patch.get(PS_TREMOR_FADERS) && ui.mouseIn(macroHeader)) {
    hint = "Edit imported controls and graph sources";
    if (in.pressed[0]) { percDetail = 11; firstFrame = true; }
  }
  for (int lfo = 0; lfo < 2; ++lfo) {
    const Rect editLfo(start + pitch * (18 + lfo), bottom, pitch - 1, 15);
    const bool hot = ui.mouseIn(editLfo);
    cv.textBox(FONT_TAB, editLfo, lfo ? "EDIT 2" : "EDIT 1", hot ? style.ink : style.led, ALIGN_CENTER);
    if (hot) {
      hint = Str::fmt("Edit Global LFO %d", lfo + 1);
      if (in.pressed[0]) { percDetail = 9 + lfo; firstFrame = true; }
    }
  }
  sourceButton(Rect(face.x, bottom + 15, start - face.x - 7, 19), "SRC", -1);
  for (int i = 0; i < PS_SOURCES; ++i) {
    int gapLeft = i == 14 ? 4 : 0;
    const int source = i >= 14 ? kPercAsMacro1 + i - 14 : ids[i];
    sourceButton(Rect(start + pitch * i + gapLeft, bottom + 15, pitch - 2 - gapLeft, 19), labels[i], source);
  }
  for (int i = 0; i < 2; ++i)
    sourceButton(Rect(start + pitch * (PS_SOURCES + i), bottom + 15, pitch - 2, 19), i ? "GL 2" : "GL 1", kPercGlfo1 + i);
}
