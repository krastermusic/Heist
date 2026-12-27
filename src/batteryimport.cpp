// Battery 4 reader. Container, FastLZ and cell/zone layouts adapted from
// NITools by Joan Roig (GPL-3.0).
// https://github.com/joanroig/nitools/tree/c4a88f81a5d31d1826bd67d2bab0464cfc236b62/src/formats
// See third_party/NITools-NOTICE.txt. All reads are bounded by their parent.
#include "batteryimport.h"
#include "engine.h"
#include "files.h"
#include "plugin.h"

Str PadParamsText(const PadParams&);

namespace {
struct Reader {
  const u8* p = nullptr;
  size_t n = 0, pos = 0;
  bool ok = true;
  Reader() {}
  Reader(const u8* p_, size_t n_) : p(p_), n(n_) {}
  const u8* take(size_t k) {
    if (!ok || k > n - pos) { ok = false; return nullptr; }
    const u8* r = p + pos; pos += k; return r;
  }
  uint64_t num(int bytes) {
    const u8* b = take(bytes);
    uint64_t v = 0;
    if (b) for (int i = 0; i < bytes; ++i) v |= (uint64_t)b[i] << (8 * i);
    return v;
  }
  Reader sub(uint64_t k) {
    if (k > n - pos) { ok = false; return Reader(); }
    const u8* b = take((size_t)k); return Reader(b, (size_t)k);
  }
  bool done() const { return ok && pos == n; }
  Str text() {
    uint64_t count = num(4);
    if (!ok || count > 32768) { ok = false; return Str(); }
    const u8* b = take((size_t)count * 2);
    Str out;
    for (size_t i = 0; b && i < count; ++i) {
      unsigned c = b[2*i] | b[2*i+1] << 8;
      if (!c || c == '\n' || c == '\r') { ok = false; return Str(); }
      if (c >= 0xd800 && c <= 0xdbff) {
        if (++i >= count) { ok = false; return Str(); }
        unsigned d = b[2*i] | b[2*i+1] << 8;
        if (d < 0xdc00 || d > 0xdfff) { ok = false; return Str(); }
        c = 0x10000 + ((c - 0xd800) << 10) + d - 0xdc00;
      } else if (c >= 0xdc00 && c <= 0xdfff) { ok = false; return Str(); }
      char s[5] = {};
      if (c < 128) s[0] = (char)c;
      else if (c < 2048) { s[0] = (char)(192 | c >> 6); s[1] = (char)(128 | (c & 63)); }
      else if (c < 65536) { s[0] = (char)(224 | c >> 12); s[1] = (char)(128 | ((c >> 6) & 63)); s[2] = (char)(128 | (c & 63)); }
      else { s[0] = (char)(240 | c >> 18); s[1] = (char)(128 | ((c >> 12) & 63)); s[2] = (char)(128 | ((c >> 6) & 63)); s[3] = (char)(128 | (c & 63)); }
      out += s;
    }
    return out;
  }
  Reader chunk(unsigned& tag) { tag = (unsigned)num(2); return sub(num(4)); }
};

struct ContainerMatch {
  Reader compressed, document;
  int nc = 0, nd = 0;
  bool battery = false;
};

bool ClassHeader(Reader r, ContainerMatch& found, int depth) {
  if (depth > 64 || r.n < 12) return false;
  const u8* tag = r.take(4);
  unsigned id = (unsigned)r.num(4), ver = (unsigned)r.num(4);
  if (!tag || ver != 1) return false;
  if (!memcmp(tag, "DSIN", 4) && id == 1) return r.n == 24;
  uint64_t baseSize = r.num(8);
  Reader base = r.sub(baseSize);
  if (!r.ok || !ClassHeader(base, found, depth + 1)) return false;
  if (!memcmp(tag, "DSIN", 4)) {
    Reader payload = r.sub(r.n - r.pos);
    if (id == 115) { found.compressed = payload; ++found.nc; }
    if (id == 109) { found.document = payload; ++found.nd; }
  }
  return r.ok;
}

bool Container(Reader& input, ContainerMatch& found, int depth) {
  if (depth > 64) return false;
  uint64_t size = input.num(8);
  if (size < 48 || size - 8 > input.n - input.pos) return false;
  Reader r = input.sub(size - 8);
  unsigned ver = (unsigned)r.num(4);
  const u8* magic = r.take(4);
  unsigned hv = (unsigned)r.num(4), reserved = (unsigned)r.num(4);
  r.take(16);
  uint64_t hs = r.num(8);
  Reader h = r.sub(hs);
  if (!r.ok || ver != 1 || !magic || memcmp(magic, "hsin", 4) || hv != 1 || reserved || !ClassHeader(h, found, 0)) return false;
  while (r.pos < r.n && r.ok) {
    r.num(4);
    const u8* tag = r.take(4);
    unsigned id = (unsigned)r.num(4);
    if (tag && !memcmp(tag, "4KIN", 4) && id == 3) found.battery = true;
    if (!r.ok || !Container(r, found, depth + 1)) return false;
  }
  return r.done();
}

bool Inflate(Reader src, Vec<u8>& dst) {
  const u8* first = src.take(1);
  if (!first) return false;
  int level = (*first >> 5) + 1, ctrl = *first & 31;
  if (level != 1 && level != 2) return false;
  const size_t limit = 64 * 1024 * 1024;
  while (src.ok) {
    if (ctrl < 32) {
      int count = ctrl + 1;
      const u8* p = src.take(count);
      if (!p || (size_t)dst.n + count > limit) return false;
      for (int i = 0; i < count; ++i) dst.push(p[i]);
    } else {
      int count = (ctrl >> 5) + 2, high = (ctrl & 31) << 8;
      if (count == 9) {
        int extra;
        do {
          extra = (int)src.num(1);
          if (!src.ok || count > (int)limit - extra) return false;
          count += extra;
        } while (level == 2 && extra == 255);
      }
      int low = (int)src.num(1), distance = high + low + 1;
      if (level == 2 && high == 7936 && low == 255) {
        int a = (int)src.num(1), b = (int)src.num(1);
        distance = (a << 8) + b + 8192;
      }
      if (!src.ok || distance > dst.n || (size_t)dst.n + count > limit) return false;
      for (int i = 0; i < count; ++i) { u8 b = dst.d[dst.n - distance]; dst.push(b); }
    }
    if (src.done()) return true;
    ctrl = (int)src.num(1);
  }
  return false;
}

bool Object(Reader& r, Reader& common, Reader& head, Reader& body, unsigned& tag) {
  if (r.num(1) != 1) return false;
  common = r.chunk(tag);
  head = r.sub(r.num(4)); body = r.sub(r.num(4));
  return r.ok;
}

bool FindChunk(Reader r, unsigned wanted, Reader& result) {
  bool seen = false;
  while (r.ok && r.pos < r.n) {
    unsigned tag; Reader c = r.chunk(tag);
    if (!r.ok) return false;
    if (tag == wanted) { if (seen) return false; result = c; seen = true; }
  }
  return r.done() && seen;
}

bool ReadPath(Reader& r, Str& path, bool auxiliary) {
  uint64_t count = r.num(4);
  if (count > 256) return false;
  bool archive = false;
  for (uint64_t i = 0; i < count && r.ok; ++i) {
    unsigned t = (unsigned)r.num(1);
    Str part;
    if (t == 1) {
      part = r.text();
      if (i || !part.empty()) return false;
      path = "/";
      continue;
    } else if (t == 6 && auxiliary && !i) { archive = true; continue; }
    else if (t == 8 && auxiliary) { r.text(); archive = true; continue; }
    else if (t == 3) part = "..";
    else if (t == 2 || t == 4) {
      part = r.text();
      if (part.empty() || strchr(part.c(), '/') || strchr(part.c(), '\\') || (t == 4 && i + 1 != count)) return false;
    } else return false;
    if (!path.empty() && path.c()[path.len - 1] != '/') path += "/";
    path += part.c();
  }
  if (archive) path = "";
  return r.ok;
}

struct Cell { Str name; Vec<unsigned> zones; };
} // namespace

bool IsBatteryKit(const char* path) {
  const char* dot = strrchr(path, '.');
  if (!dot) return false;
  const char* ext = ".nbkt";
  while (*dot && *ext) {
    char c = *dot++; if (c >= 'A' && c <= 'Z') c += 32;
    if (c != *ext++) return false;
  }
  return !*dot && !*ext;
}

bool ConvertBatteryKit(const u8* data, size_t size, const char* path, Str& out, Str& note) {
  if (!data || size < 48 || size > 64 * 1024 * 1024) return false;
  Reader source(data, size);
  ContainerMatch outer;
  if (!Container(source, outer, 0) || !source.done() || !outer.battery || outer.nc != 1) return false;
  Reader compressed = outer.compressed;
  if (compressed.num(1) != 0) return false;
  Reader stream = compressed.sub(compressed.num(4));
  compressed.take(8);
  if (!compressed.done()) return false;
  Vec<u8> unpacked;
  if (!Inflate(stream, unpacked)) return false;
  Reader doc(unpacked.d, unpacked.n);
  ContainerMatch inner;
  if (!Container(doc, inner, 0) || !doc.done() || inner.nd != 1) return false;
  Reader header = inner.document;
  if (header.num(4) != 1) return false;
  Reader legacy = header.sub(header.num(8));
  header.take(16);
  if (!header.done()) return false;
  Reader paths, kit;
  if (!FindChunk(legacy, 75, paths) || !FindChunk(legacy, 40, kit)) return false;
  unsigned pv = (unsigned)paths.num(2);
  if (pv == 2) {
    if (paths.num(4) != 1) return false;
    Str ignored;
    if (!ReadPath(paths, ignored, false)) return false;
  } else if (pv != 3) return false;
  uint64_t count = paths.num(4);
  if (count > 100000) return false;
  Vec<Str> refs;
  for (uint64_t i = 0; i < count; ++i) {
    if (pv == 3) { const u8* z = paths.take(8); if (!z) return false; for (int j = 0; j < 8; ++j) if (z[j]) return false; }
    Str& ref = refs.add();
    if (!ReadPath(paths, ref, false)) return false;
    if (pv == 3) paths.take(20);
  }
  if (pv == 2) {
    paths.take((size_t)count * 12);
    uint64_t aux = paths.num(4);
    if (aux > 100000) return false;
    for (uint64_t i = 0; i < aux; ++i) { Str ignored; if (!ReadPath(paths, ignored, true)) return false; }
    for (uint64_t i = 0; i < aux; ++i) if (paths.num(2) > 1) return false;
  }
  if (!paths.done()) return false;
  Reader common, head, body;
  unsigned tag;
  if (!Object(kit, common, head, body, tag) || !kit.done()) return false;
  size_t expected = tag == 163 ? 93 : tag == 164 ? 89 : (tag == 168 || tag == 171) ? 99 :
                    (tag == 174 || tag == 175 || tag == 178) ? 113 : 0;
  if (!expected || common.n != expected) return false;
  common.take(48);
  unsigned rows = (unsigned)common.num(4), cols = (unsigned)common.num(4);
  if (!rows || rows > 8 || !cols || cols > 16) return false;
  Str name = head.text();
  Reader cells, zones;
  if (!head.ok || !FindChunk(body, 51, cells) || !FindChunk(body, 52, zones) || cells.num(4) != 128) return false;
  Cell cell[128];
  for (int i = 0; i < 128; ++i) {
    if (!Object(cells, common, head, body, tag) || tag != 149) return false;
    cell[i].name = head.text();
    if (!head.ok) return false;
  }
  if (!cells.done()) return false;
  uint64_t nz = zones.num(4);
  if (nz > 100000) return false;
  for (uint64_t i = 0; i < nz; ++i) {
    unsigned id = (unsigned)zones.num(4);
    if (!Object(zones, common, head, body, tag)) return false;
    size_t off = tag == 152 && head.n == 76 ? 42 : tag == 154 && head.n == 82 ? 48 : 0;
    if (!off || id >= 128) return false;
    head.take(off);
    unsigned sample = (unsigned)head.num(4);
    if (!head.ok || sample >= (unsigned)refs.n) return false;
    cell[id].zones.push(sample);
  }
  if (!zones.done()) return false;
  const char* slash = strrchr(path, '/');
  const char* back = strrchr(path, '\\');
  if (back && (!slash || back > slash)) slash = back;
  Str dir;
  if (slash) dir.set(path, (int)(slash - path));
  out = Str::fmt("HEIST 2 %d\n", PLUG_VERSION);
  unsigned loaded = 0, extra = 0, missing = 0, skipped = 0;
  for (unsigned row = 0; row < rows; ++row) for (unsigned col = 0; col < cols; ++col) {
    unsigned pad = row * cols + col;
    Cell& c = cell[row * 16 + col];
    if (c.zones.n == 0) continue;
    if (pad >= Engine::kPads) { ++skipped; continue; }
    if (c.zones.n > 1) extra += c.zones.n - 1;
    Str ref = refs[c.zones[0]];
    if (ref.empty()) { ++missing; continue; }
    bool absolute = ref.c()[0] == '/' || (ref.len > 2 && ref.c()[1] == ':');
    Str full = absolute ? ref : JoinPath(dir.c(), ref.c());
    if (!FileExists(full.c())) {
      // Older kits can contain a Windows absolute path. Recover its Samples
      // suffix only under the kit's library, without guessing by basename.
      const char* s = strstr(ref.c(), "Samples/");
      const char* kits = strstr(path, "/Kits/");
      if (s && kits) {
        Str root; root.set(path, (int)(kits - path));
        Str candidate = JoinPath(root.c(), s);
        if (FileExists(candidate.c())) full = candidate;
      }
    }
    if (!FileExists(full.c())) ++missing;
    if (!c.name.empty()) out += Str::fmt("padname %u %s\n", pad, c.name.c()).c();
    out += Str::fmt("file %u %s\n", pad, full.c()).c();
    ++loaded;
  }
  if (!loaded) return false;
  out += "end\n";
  note = Str::fmt("%u cells, %u missing files, %u extra zones, %u cells beyond pad limit", loaded, missing, extra, skipped);
  return true;
}
