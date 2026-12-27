// Layer unison is an explicit, reversible layer-building operation. Voice 1 is
// the selected layer; subsequent voices use the following layer slots, wrapping.
static const char* const kUnisonPresets[] = {
  "Classic Unison", "Wide Unison", "Super Saw", "Sub Octave",
  "Octave Stack", "Fifth Stack", "Octave & Fifth", "Stereo Detune", "Custom"
};
static constexpr int kUnisonFactories = 8;
void App::unisonPreset(int index) {
  auto& u = unison;
  u.preset = index;
  if (index >= kUnisonFactories) return;
  u.spread = u.detune = 1;
  static const int oct[][8] = {
    {}, {}, {}, {0,-1,-1,0,0,-1,-1,0}, {0,1,-1,0,1,-1,2,-2}, {}, {0,1,0,-1,1,0,-1,2}, {}
  };
  static const int semi[][8] = {
    {}, {}, {}, {}, {}, {0,7,0,7,0,7,0,7}, {0,0,7,0,7,7,0,0}, {}
  };
  static const int fine[][8] = {
    {0,-5,5,-9,9,-14,14,0}, {0,-7,7,-12,12,-17,17,22},
    {0,-9,9,-17,17,-24,24,31}, {}, {}, {}, {}, {0,-4,4,-8,8,-12,12,16}
  };
  for (int i = 0; i < Pad::kLayers; ++i) {
    auto& v = u.voice[i];
    v.octave = oct[index][i]; v.semi = semi[index][i]; v.fine = fine[index][i];
    const int strength = index == 0 ? 35 : index == 7 ? 80 : 100;
    v.pan = i == 0 ? 0 : (i & 1 ? -1 : 1) * ((i + 1) / 2) * strength / 4;
    v.pan = Clamp(v.pan, -100, 100);
    v.on = i < u.count;
  }
}
void App::unisonRandom(bool pan, bool fine) {
  auto& u = unison;
  auto rnd = [&]() { u.seed = 1664525u * u.seed + 1013904223u; return (int)((u.seed >> 8) % 201) - 100; };
  for (int i = 1; i < u.count; ++i) {
    auto& v = u.voice[i];
    if (u.symmetric && !(i & 1)) {
      if (pan) v.pan = -u.voice[i-1].pan;
      if (fine) v.fine = -u.voice[i-1].fine;
    } else {
      if (pan) v.pan = rnd();
      if (fine) v.fine = rnd() / 4;
    }
  }
  u.preset = kUnisonFactories;
}
void App::openUnison(int pad, int layer) {
  auto& u = unison;
  if (u.engine >= 0) return;
  for (int i = 0; i < Pad::kLayers; ++i) {
    if (p->E().pads[pad].layerP(i).llock) { p->setStatus("Unlock all layers on this pad before building Unison"); return; }
  }
  u.engine = p->cur; u.pad = pad; u.source = layer; u.serial = p->stateSerial;
  u.count = 4; u.level = 0; u.autoGain = u.symmetric = true; u.preview = false; u.seed = 1;
  Pad& pd = p->E().pads[pad];
  for (int i = 0; i < Pad::kLayers; ++i) {
    auto& dst = u.original[i];
    dst.params = pd.layerP(i);
    dst.sample = pd.layerSample(i);
    if (dst.sample) ++dst.sample->refs;
    dst.missing = pd.layerMissing(i);
    memcpy(dst.name, pd.lname[i], sizeof dst.name);
    memcpy(dst.markers, pd.missMk[i], sizeof dst.markers);
    auto& chain = pd.layerFx(i);
    dst.fxMix = chain.mix; dst.fxPower = chain.power; dst.fxPreset = chain.preset;
    for (int k = 0; k < FxChain::kSlots; ++k) {
      auto& slot = chain.s[k];
      dst.fxText[k] = "";
      if (slot.type != FX_NONE) FxSaveSlot(slot, dst.fxText[k]);
      memcpy(dst.fxMod[k], slot.pmod, sizeof slot.pmod); dst.fxModOn[k] = slot.pmodOn;
    }
  }
  u.name.setText("My Unison");
  u.files.clear();
  Str folder = HeistFolder("Unison Presets");
  if (!folder.empty()) ListFolder(folder.c(), u.files, ".heistunison");
  unisonPreset(1);
  panel = PANEL_UNISON; firstFrame = true;
}
void App::unisonWrite(bool restore) {
  auto& u = unison;
  Engine& e = p->engs[u.engine];
  Pad& pd = e.pads[u.pad];
  Plugin::AudioPause pause(p);
  const int epoch = AtomicLoad(&e.epoch);
  const auto& source = u.original[u.source];
  bool customPan = false;
  for (int i = 0; i < u.count; ++i) customPan |= u.voice[i].pan != 0;
  for (int i = 0; i < Pad::kLayers; ++i) {
    const int l = restore ? i : (u.source + i) % Pad::kLayers;
    const auto& src = restore ? u.original[l] : source;
    const bool active = restore || i < u.count;
    PadParams params = active ? src.params : PadParams();
    if (!restore && active) {
      const auto& v = u.voice[i];
      const float pitch = params.octave * 12 + params.tune + 12 * v.octave + v.semi;
      params.octave = Clamp(truncf(pitch / 12), -4.f, 4.f);
      params.tune = Clamp(pitch - 12 * params.octave, -12.f, 12.f);
      params.fine = Clamp(params.fine + v.fine * u.detune, -100.f, 100.f);
      // A centered stack can be widened immediately with the Stereo macro.
      const float pan = customPan ? v.pan * .01f :
                        i == 0 ? 0.f : (i & 1 ? -1.f : 1.f) * ((i + 1) / 2) / Max(1, u.count / 2);
      params.pan = Clamp(params.pan + pan * u.spread, -1.f, 1.f);
      const float compensation = u.autoGain ? -20.f * log10f((float)u.count) : 0;
      params.level = Clamp(params.level + u.level + compensation, -60.f, 12.f);
      params.llock = 0;
    }
    if (l == 0 && !restore) PadKeepPadFields(params, pd.p);
    pd.layerP(l) = params;
    e.setLayerSample(u.pad, l, active ? src.sample : nullptr);
    pd.layerMissing(l) = active ? src.missing : Str();
    memcpy(pd.lname[l], active ? src.name : "", active ? sizeof src.name : 1);
    if (active) memcpy(pd.missMk[l], src.markers, sizeof src.markers);
    else { pd.missMk[l][0] = -2; pd.lname[l][0] = 0; }
    auto& chain = pd.layerFx(l);
    chain.mix = active ? src.fxMix : 1; chain.power = active ? src.fxPower : 1;
    chain.preset = active ? src.fxPreset : -1;
    for (int k = 0; k < FxChain::kSlots; ++k) {
      auto& slot = chain.s[k];
      if (active && !src.fxText[k].empty()) FxLoadSlot(slot, src.fxText[k].c(), p->sr, e.fxGy, epoch);
      else if (slot.type != FX_NONE) FxSetType(slot, FX_NONE, p->sr, e.fxGy, epoch);
      if (active) { memcpy(slot.pmod, src.fxMod[k], sizeof slot.pmod); slot.pmodOn = src.fxModOn[k]; }
      else { memset(slot.pmod, 0, sizeof slot.pmod); slot.pmodOn = 0; }
    }
  }
  if (!restore) pd.p.layerMode = LAYERS_ALL;
}
void App::closeUnison(bool apply) {
  auto& u = unison;
  if (u.engine < 0) { panel = PANEL_NONE; return; }
  const bool sameState = u.serial == p->stateSerial;
  const bool valid = sameState && u.engine == p->cur;
  if (u.preview && sameState) { p->engs[u.engine].post(MSG_RELEASE_GUI, 0, 0); unisonWrite(true); }
  if (apply && valid) {
    unisonWrite(false);
    ++p->loadSerial;
    p->setStatus("Unison applied to the pad in All Layers mode");
  }
  Engine& e = p->engs[u.engine];
  for (auto& layer : u.original) {
    if (layer.sample && --layer.sample->refs <= 0) e.graveyard.push({layer.sample, AtomicLoad(&e.epoch)});
    layer.sample = nullptr;
  }
  u.engine = -1; u.preview = false; panel = PANEL_NONE; firstFrame = true;
}
static void UnisonNumber(int v, char* out) { sprintf(out, "%d", v); }
static void UnisonSigned(int v, char* out) { sprintf(out, v > 0 ? "+%d" : "%d", v); }
static void UnisonPan(int v, char* out) {
  if (!v) strcpy(out, "C"); else sprintf(out, v < 0 ? "L%d" : "R%d", abs(v));
}
static Str UnisonText(const App::UnisonState& u) {
  Str s = Str::fmt("HEIST UNISON 1\n%d %.6g %.6g %.6g %d %d\n", u.count, u.spread, u.detune, u.level, u.autoGain, u.symmetric);
  for (const auto& v : u.voice) s += Str::fmt("%d %d %d %d\n", v.octave, v.semi, v.fine, v.pan).c();
  return s;
}
static bool ReadUnison(const char* text, App::UnisonState& u) {
  int count, ag, sym, used = 0;
  float spread, detune, level;
  if (sscanf(text, "HEIST UNISON 1\n%d %f %f %f %d %d%n", &count, &spread, &detune, &level, &ag, &sym, &used) != 6 ||
      !isfinite(spread) || !isfinite(detune) || !isfinite(level)) return false;
  App::UnisonVoice voices[Pad::kLayers];
  const char* at = text + used;
  for (auto& v : voices) {
    int n = 0;
    if (sscanf(at, "%d %d %d %d%n", &v.octave, &v.semi, &v.fine, &v.pan, &n) != 4) return false;
    at += n;
    v.octave = Clamp(v.octave, -4, 4); v.semi = Clamp(v.semi, -12, 12);
    v.fine = Clamp(v.fine, -100, 100); v.pan = Clamp(v.pan, -100, 100);
  }
  u.count = Clamp(count, 1, 8); u.spread = Clamp(spread, 0.f, 1.f); u.detune = Clamp(detune, 0.f, 2.f);
  u.level = Clamp(level, -24.f, 12.f); u.autoGain = ag != 0; u.symmetric = sym != 0;
  memcpy(u.voice, voices, sizeof voices);
  return true;
}
void App::saveUnisonPreset() {
  const Str dir = HeistFolder("Unison Presets");
  if (dir.empty() || unison.name.text.empty()) { p->setStatus("Enter a preset name"); return; }
  const Str name = SafeFileName(unison.name.text.c()), data = UnisonText(unison);
  const Str path = JoinPath(dir.c(), Str::fmt("%s.heistunison", name.c()).c());
  if (!WriteWholeFile(path.c(), data.c(), data.len)) { p->setStatus("Could not save Unison preset"); return; }
  unison.files.clear(); ListFolder(dir.c(), unison.files, ".heistunison");
  p->setStatus(Str::fmt("Saved Unison preset %s", name.c()).c());
}
void App::drawUnison() {
  auto& u = unison;
  if (u.engine < 0) { panel = PANEL_NONE; return; }
  if (u.serial != p->stateSerial || u.engine != p->cur) { closeUnison(false); return; }
  const int w = Min(650, W - 12), h = Min(480, H - 12);
  const Rect box((W - w) / 2, (H - h) / 2, w, h);
  PanelBox(cv, box, "Unison");
  const int x = box.x + 16, y = box.y;
  bool changed = false;
  cv.textBox(FONT_SMALL, Rect(x, y + 35, 80, 16), "Voices", Col.boxInk);
  int count = u.count;
  if (ui.stepper(HashId("unison.count"), Rect(x, y + 51, 82, 22), &count, 1, 8, UnisonNumber)) {
    u.count = count; u.preset = kUnisonFactories; changed = true;
  }
  const char* options[128];
  int fileIndex[128], n = 0;
  for (int i = 0; i <= kUnisonFactories; ++i) { options[n] = kUnisonPresets[i]; fileIndex[n++] = -1; }
  for (int i = 0; i < u.files.n && n < 128; ++i) if (!u.files[i].dir) {
    options[n] = u.files[i].name.c(); fileIndex[n++] = i;
  }
  cv.textBox(FONT_SMALL, Rect(x + 95, y + 35, 170, 16), "Preset", Col.boxInk);
  const int chosen = dropdown(HashId("unison.preset"), Rect(x + 95, y + 51, 175, 22),
                              kUnisonPresets[Clamp(u.preset, 0, kUnisonFactories)], options, n);
  if (chosen >= 0) {
    if (fileIndex[chosen] < 0) { if (chosen < kUnisonFactories) { unisonPreset(chosen); changed = true; } }
    else {
      Vec<u8> data; long long size = 0;
      if (ReadFileHead(u.files[fileIndex[chosen]].path.c(), data, 8192, &size) && size == data.n) {
        data.push(0);
        if (ReadUnison((const char*)data.d, u)) { u.preset = kUnisonFactories; changed = true; }
        else p->setStatus("Invalid Unison preset");
      }
    }
  }
  cv.textBox(FONT_SMALL, Rect(x + 284, y + 35, w - 315, 16),
             Str::fmt("Anchor: pad %d, layer %d", u.pad + 1, u.source + 1).c(), Col.boxInk);
  if (btn(HashId("unison.auto"), Rect(x + 284, y + 51, 82, 22), "Auto gain", u.autoGain)) { u.autoGain = !u.autoGain; changed = true; }
  if (btn(HashId("unison.sym"), Rect(x + 373, y + 51, 92, 22), "Symmetric", u.symmetric)) u.symmetric = !u.symmetric;

  const int top = y + 84;
  cv.fill(Rect(x, top, w - 32, 1), Col.line);
  const char* headings[] = {"Voice", "Octave", "Semitone", "Fine (ct)", "Pan"};
  const int cols[] = {0, 94, 194, 294, 394};
  for (int j = 0; j < 5; ++j) cv.textBox(FONT_SMALL, Rect(x + cols[j], top + 3, 92, 17), headings[j], Col.boxInk);
  const int rowH = Max(19, Min(25, (h - 217) / 8));
  for (int i = 0; i < 8; ++i) {
    const int ry = top + 22 + i * rowH;
    auto& v = u.voice[i];
    const bool active = i < u.count;
    if (i == 0) cv.textBox(FONT_SMALL, Rect(x, ry, 85, rowH - 2), "1  Anchor", Col.boxInk);
    else if (btn(HashId("unison.voice", i), Rect(x, ry, 82, rowH - 2),
                 Str::fmt("%d  %s", i + 1, active ? "On" : "Add").c(), active)) {
      if (active) {
        for (int j = i; j < 7; ++j) u.voice[j] = u.voice[j+1];
        u.voice[7] = {}; --u.count;
      } else if (i == u.count) ++u.count;
      changed = true;
    }
    if (!active) continue;
    auto step = [&](int col, int& value, int lo, int hi, void (*fmt)(int, char*)) {
      const Rect field(x + cols[col], ry, 84, rowH - 3);
      // Reset the three signed offsets without letting the second click step them.
      const bool reset = col >= 2 && ui.mouseIn(field) && in.dbl;
      const bool pressed = in.pressed[0];
      if (reset) { value = 0; ui.active = 0; in.pressed[0] = false; }
      const bool edited = ui.stepper(HashId("unison.value", i * 4 + col), field, &value, lo, hi, fmt);
      in.pressed[0] = pressed;
      if (reset || edited) { u.preset = kUnisonFactories; changed = true; }
    };
    step(1, v.octave, -4, 4, UnisonSigned);
    step(2, v.semi, -12, 12, UnisonSigned);
    step(3, v.fine, -100, 100, UnisonSigned);
    step(4, v.pan, -100, 100, UnisonPan);
  }
  const int lower = top + 23 + 8 * rowH + 3;
  auto knob = [&](const char* id, int cx, const char* label, float& value, float lo, float hi, float def,
                  void (*fmt)(float, char*)) {
    if (gknob(id, cx, lower + 20, 28, label, label, &value, lo, hi, def, false, fmt)) { changed = true; u.preset = kUnisonFactories; }
  };
  knob("unison.spread", x + 24, "Stereo", u.spread, 0, 1, 1, FmtPctPlain);
  knob("unison.detune", x + 91, "Detune", u.detune, 0, 2, 1, FmtPctPlain);
  knob("unison.level", x + 158, "Level", u.level, -24, 12, 0, FmtGainDb);
  if (btn(HashId("unison.randpan"), Rect(x + 204, lower + 1, 74, 20), "Pan rnd")) { unisonRandom(true, false); changed = true; }
  if (btn(HashId("unison.randfine"), Rect(x + 282, lower + 1, 74, 20), "Fine rnd")) { unisonRandom(false, true); changed = true; }
  if (btn(HashId("unison.randboth"), Rect(x + 360, lower + 1, 74, 20), "Both")) { unisonRandom(true, true); changed = true; }
  textField(HashId("unison.name"), u.name, Rect(x + 204, lower + 26, 142, 20), FONT_NORMAL, Col.text, 48);
  if (btn(HashId("unison.save"), Rect(x + 350, lower + 26, 84, 20), "Save preset")) saveUnisonPreset();

  cv.textBox(FONT_SMALL, Rect(x, box.b() - 57, w - 32, 17),
             "Apply replaces the pad's other layers and enables All Layers.", Col.boxInk);
  const int by = box.b() - 32;
  bool audition = btn(HashId("unison.audition"), Rect(x, by, 88, 22), u.preview ? "Stop audition" : "Audition", u.preview);
  bool cancel = btn(HashId("unison.cancel"), Rect(box.r() - 174, by, 74, 22), "Cancel");
  bool apply = btn(HashId("unison.apply"), Rect(box.r() - 94, by, 78, 22), "Apply", true);
  for (int i = 0; i < in.nkeys; ++i) if (in.keys[i] == KEY_ESC && !ui.menu.open && !u.name.active) cancel = true;
  if (cancel || apply) { closeUnison(apply && !cancel); return; }
  if (audition || (changed && u.preview)) {
    const bool restart = !u.preview || !audition;
    if (u.preview) { p->engs[u.engine].post(MSG_RELEASE_GUI, 0, 0); unisonWrite(true); u.preview = false; }
    if (restart) {
      unisonWrite(false); u.preview = true;
      p->engs[u.engine].post(MSG_TRIGGER, u.pad, 110);
    }
  }
}
