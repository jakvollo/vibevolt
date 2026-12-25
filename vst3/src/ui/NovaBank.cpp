#include "NovaBank.h"

#include <atomic>
#include <thread>
#include <algorithm>
#include <cstring>
#include <string>

#include "Skin.h"

namespace VibeVolt::Ui::Nova {
namespace {
using Ramp = std::array<uint32_t, 10>;
constexpr Ramp kSteelRamp{0xff05080du, 0xff0f151eu, 0xff1a2431u, 0xff283648u, 0xff3b4d63u, 0xff556b82u, 0xff768ca1u, 0xff9eb3c4u, 0xffcbdae5u, 0xfff4faffu};
constexpr Ramp kDarkRamp{0xff05080du, 0xff0b1018u, 0xff131b27u, 0xff1e2a3au, 0xff2c3c50u, 0xff40536au, 0xff5b7087u, 0xff8097abu, 0xffafc2d1u, 0xffe2edf5u};
constexpr Ramp kNavyRamp{0xff04060bu, 0xff080c14u, 0xff0c121du, 0xff111927u, 0xff172234u, 0xff1f2d44u, 0xff2a3c58u, 0xff3b5272u, 0xff567394u, 0xff86a4c2u};
constexpr Ramp kPaleRamp{0xff2a3644u, 0xff445466u, 0xff64778bu, 0xff8799abu, 0xffa3b4c3u, 0xffb8c7d4u, 0xffc9d6e0u, 0xffd9e4ecu, 0xffe9f1f6u, 0xfffafdffu};
constexpr uint8_t kB4[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

uint32_t mixc(uint32_t a, uint32_t b, float t) {
  auto ch = [&](int s) { const float x = float((a >> s) & 255), y = float((b >> s) & 255); return uint32_t(std::clamp(x + (y - x) * t, 0.0f, 255.0f) + 0.5f) << s; };
  return 0xff000000u | ch(16) | ch(8) | ch(0);
}
Ramp enamelRamp(const Tone& t) {
  const uint32_t D = t.deep, L = t.light, W = 0xffffffffu, K = 0xff000000u;
  return {kSteelRamp[0], mixc(K, D, 0.35f), mixc(K, D, 0.6f), mixc(K, D, 0.9f), mixc(D, L, 0.35f), mixc(D, L, 0.7f), L, mixc(L, W, 0.25f), mixc(L, W, 0.55f), mixc(L, W, 0.85f)};
}
// Dwa przejścia średniej kroczącej = miękkie rozmycie.
// Duże płyty liczą się w kilku pasmach naraz; wątki kończą się przed powrotem z funkcji.
template <class F> void rows(int h, size_t samples, const F& f) {
  const int n = samples < 60000 ? 1 : std::clamp(int(std::thread::hardware_concurrency()) / 2, 1, std::min(6, h));
  std::vector<std::jthread> pool;
  for (int k = 1; k < n; ++k) pool.emplace_back([&f, h, n, k] { f(h * k / n, h * (k + 1) / n); });
  f(0, h / n);
}

void blur(std::vector<float>& a, std::vector<float>& b, int w, int h, int k) {
  if (b.size() < a.size()) b.resize(a.size());
  const float inv = 1.0f / float(2 * k + 1);
  const size_t n = size_t(w) * size_t(h);
  auto row = [&](std::vector<float>& v, int y) { return v.data() + size_t(std::clamp(y, 0, h - 1)) * size_t(w); };
  for (int pass = 0; pass < 2; ++pass) {
    rows(h, n, [&](int y0, int y1) {
      for (int y = y0; y < y1; ++y) {
        const float* p = row(a, y);
        float* o = row(b, y);
        float s = 0.0f;
        for (int i = -k; i <= k; ++i) s += p[std::clamp(i, 0, w - 1)];
        for (int i = 0; i < w; ++i) { o[i] = s * inv; s += p[std::min(w - 1, i + k + 1)] - p[std::max(0, i - k)]; }
      }
    });
    // Pionowo całymi wierszami: ta sama suma krocząca, ale bez skakania po pamięci.
    rows(w, n, [&](int x0, int x1) {
      std::vector<float> sum(size_t(x1 - x0));
      for (int i = -k; i <= k; ++i) { const float* p = row(b, i); for (int x = x0; x < x1; ++x) sum[size_t(x - x0)] += p[x]; }
      for (int y = 0; y < h; ++y) {
        const float *in = row(b, y + k + 1), *out = row(b, y - k);
        float* o = row(a, y);
        for (int x = x0; x < x1; ++x) { float& s = sum[size_t(x - x0)]; o[x] = s * inv; s += in[x] - out[x]; }
      }
    });
  }
}
}  // namespace

Tone toneOf(uint32_t accent) {
  SkinKit::Hsv c = SkinKit::toHsv(accent | 0xff000000u);
  if (c.s < 0.12) return {0xffcfdbe6u, 0xff566a80u};
  const double deg = c.h * 60.0, deep = deg > 34.0 && deg < 70.0 ? c.h - 14.0 / 60.0 : c.h;  // cień żółci idzie w pomarańcz, nie w oliwkę
  return {SkinKit::fromHsv({c.h, std::min(c.s, 0.76), std::max(c.v, 0.96)}), SkinKit::fromHsv({deep, std::clamp(c.s * 1.2, 0.6, 0.86), 0.58})};
}
uint32_t steel(int i) { return kSteelRamp[size_t(std::clamp(i, 0, 9))]; }
uint32_t inkOf(uint32_t accent, float white) { return mixc(toneOf(accent).light, 0xffffffffu, white); }
float bayer(int x, int y) { return (float(kB4[(y & 3) * 4 + (x & 3)]) + 0.5f) / 16.0f; }
uint32_t emit(const Tone& t, float e, float th) {
  switch (std::clamp(int(e * 6.0f + th * 0.9f), 0, 6)) {
    case 0: return 0xff060606u;
    case 1: return mixc(0xff000000u, t.deep, 0.45f);
    case 2: return t.deep;
    case 3: return mixc(t.deep, t.light, 0.55f);
    case 4: return t.light;
    case 5: return mixc(t.light, 0xffffffffu, 0.55f);
    default: return 0xffffffffu;
  }
}

uint64_t Bank::key(std::initializer_list<int64_t> parts) {
  uint64_t k = 1469598103934665603ull;
  for (int64_t p : parts) { k ^= uint64_t(p) + 0x9e3779b97f4a7c15ull + (k << 6) + (k >> 2); k *= 1099511628211ull; }
  return k;
}

const Baked& Bank::get(uint64_t id, int w, int h, int q, uint32_t accent, int shadow, bool live, const Shape& f) {
  if (const auto it = cache_.find(id); it != cache_.end()) return it->second;
  w = std::max(1, w);
  h = std::max(1, h);
  const int W = w * q, H = h * q;
  const size_t N = size_t(W) * size_t(H);
  auto& [p, soft, hi, glow, tmp] = work_;
  if (p.size() < N) { p.resize(N); soft.resize(N); hi.resize(N); }
  std::atomic<bool> anyLit{false};
  rows(h, N, [&](int y0, int y1) {
    bool some = false;
    for (int y = y0 * q; y < y1 * q; ++y) for (int x = 0; x < W; ++x) {
      Px& s = p[size_t(y) * size_t(W) + size_t(x)];
      s = f((float(x) + 0.5f) / float(q), (float(y) + 0.5f) / float(q));
      soft[size_t(y) * size_t(W) + size_t(x)] = hi[size_t(y) * size_t(W) + size_t(x)] = s.h;
      some = some || s.e > 0.02f;
    }
    if (some) anyLit = true;
  });
  const bool lit = anyLit;
  blur(soft, tmp, W, H, std::max(1, int(1.7f * float(q) + 0.5f)));
  if (lit) {
    if (glow.size() < N) glow.resize(N);
    for (size_t i = 0; i < N; ++i) glow[i] = p[i].e;
    blur(glow, tmp, W, H, std::max(1, int(2.4f * float(q) + 0.5f)));
  }
  int sx[9], sy[9];
  float drop[9];
  for (int k = 1; k < 9; ++k) { const float o = float(k) * 0.66f; sx[k] = int(o * 0.61f * float(q) + 0.5f); sy[k] = int(o * 0.79f * float(q) + 0.5f); drop[k] = o * 0.62f; }

  const Tone tone = toneOf(accent);
  const Ramp enamel = enamelRamp(tone);
  const Ramp* mats[5] = {&kSteelRamp, &kDarkRamp, &kNavyRamp, &enamel, &kPaleRamp};
  std::vector<float> S(size_t(w) * size_t(h)), M(S.size()), E(S.size()), G(S.size());
  const float inv = 1.0f / float(q * q), gq = float(q) * 0.5f;
  rows(h, N, [&](int y0, int y1) {
    for (int y = y0 * q; y < y1 * q; ++y) for (int x = 0; x < W; ++x) {
      const size_t i = size_t(y) * size_t(W) + size_t(x), d = size_t(y / q) * size_t(w) + size_t(x / q);
      const Px& s = p[i];
      E[d] += s.e * inv;
      if (lit) G[d] += glow[i] * inv;
      if (!s.k) continue;
      M[d] += inv;
      const float gx = (hi[i + (x + 1 < W ? 1u : 0u)] - hi[i - (x > 0 ? 1u : 0u)]) * gq, gy = (hi[i + (y + 1 < H ? size_t(W) : 0u)] - hi[i - (y > 0 ? size_t(W) : 0u)]) * gq;
      const float nz = 1.0f / std::sqrt(1.0f + gx * gx + gy * gy), nx = -gx * nz, ny = -gy * nz;
      const float d1 = std::clamp(-0.519f * nx - 0.679f * ny + 0.519f * nz, 0.0f, 1.0f), d2 = std::clamp(0.373f * nx + 0.692f * ny + 0.618f * nz, 0.0f, 1.0f);
      float sp = std::clamp(-0.298f * nx - 0.39f * ny + 0.871f * nz, 0.0f, 1.0f);
      sp *= sp; sp *= sp; sp *= sp; sp *= sp;
      float sh = 0.0f;
      for (int k = 1; k < 9; ++k) {
        if (x < sx[k] || y < sy[k]) break;
        const float over = hi[i - size_t(sy[k]) * size_t(W) - size_t(sx[k])] - s.h - drop[k];
        if (over > 0.0f) sh = std::max(sh, sm(0.0f, 1.0f, over));
      }
      const float ao = std::clamp((soft[i] - s.h) * 0.21f, 0.0f, 1.0f);
      const float v = 0.10f + 0.60f * d1 * (1.0f - 0.72f * sh) + 0.13f * d2 + 0.85f * sp * (1.0f - 0.8f * sh) - 0.34f * ao - 0.24f * s.dk + s.ad;
      S[d] += std::clamp(0.46f + (v - 0.46f) * 1.22f, 0.0f, 1.0f) * inv;
    }
  });

  Baked out;
  out.w = w + (shadow ? 2 : 0);
  out.h = h + shadow;
  out.img.create(out.w, out.h, BL_FORMAT_PRGB32);
  if (live) { out.base.assign(size_t(out.w) * size_t(out.h), 0u); out.e.assign(out.base.size(), 0.0f); }
  BLImageData data{};
  out.img.make_mutable(&data);
  auto solid = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && M[size_t(y) * size_t(w) + size_t(x)] >= 0.5f; };
  for (int y = 0; y < out.h; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + intptr_t(y) * data.stride);
    for (int x = 0; x < out.w; ++x) {
      row[x] = shadow && solid(x - 1, y - shadow) ? 0xa6000000u : 0u;
      if (!solid(x, y)) continue;
      const size_t d = size_t(y) * size_t(w) + size_t(x);
      const float th = bayer(x, y), e = E[d], v = std::min(1.0f, S[d] / std::max(0.5f, M[d]));
      uint32_t c = (*mats[p[size_t(y * q + q / 2) * size_t(W) + size_t(x * q + q / 2)].m])[size_t(std::clamp(int(v * 9.0f + th), 0, 9))];
      if (lit) {
        const float lev = std::floor(std::clamp(G[d] * 1.5f, 0.0f, 0.75f) * 4.0f + th) * 0.25f;
        if (lev > 0.0f) c = mixc(c, tone.light, lev * 0.45f);
      }
      if (e < 0.3f && !(solid(x - 1, y) && solid(x + 1, y) && solid(x, y - 1) && solid(x, y + 1))) c = kSteelRamp[0];
      row[x] = e > 0.13f ? emit(tone, e, th) : c;
      if (live) { out.base[size_t(y) * size_t(out.w) + size_t(x)] = c; out.e[size_t(y) * size_t(out.w) + size_t(x)] = e; }
    }
  }
  bytes_ += out.base.size() * 8u + size_t(out.w) * size_t(out.h) * 4u + 256u;
  return cache_.emplace(id, std::move(out)).first->second;
}

BLImageData Bank::scratch(int w, int h) {
  if (scratch_.width() < w || scratch_.height() < h) scratch_.create(std::max(w, scratch_.width()), std::max(h, scratch_.height()), BL_FORMAT_PRGB32);
  BLImageData d{};
  scratch_.make_mutable(&d);
  for (int y = 0; y < h; ++y) std::memset(static_cast<uint8_t*>(d.pixel_data) + intptr_t(y) * d.stride, 0, size_t(w) * 4u);
  return d;
}
void Bank::blitScratch(BLContext& ctx, int x, int y, int w, int h) const { ctx.blit_image(BLPointI(x, y), scratch_, BLRectI(0, 0, w, h)); }

void Bank::beginFrame() {
  sections_.clear();
  rows_.clear();
  if (!work_.p.empty()) work_ = {};
  if (bytes_ > (size_t(64) << 20)) { cache_.clear(); bytes_ = 0; }  // tylko między klatkami, bo rysowanie trzyma referencje
}
void Bank::beginSection(double x, double y, double w, double h) { sections_.push_back({x, y, w, h, -1, -1}); }

namespace {
struct Role { const char* word; int kind; };
// 0 turbina, 1 działko, 2 kapsuła, 3 reaktor, 4 orbita
constexpr Role kKnobRoles[] = {{"CUTOFF", 0}, {"PEAK", 3}, {"RES", 3}, {"VOL", 1}, {"LEVEL", 1}, {"LVL", 1}, {"SUS", 1}, {"MIX", 1}, {"PITCH", 4}, {"TUNE", 4}, {"FINE", 4}, {"PAN", 4}, {"RATE", 4}, {"DELAY", 4}, {"DLY", 4}, {"HOLD", 4}, {"FREQ", 0}, {"ATK", 0}, {"PW", 3}, {"DEC", 3}, {"REL", 2}, {"WAVE", 2}, {"ENV", 2}, {"AMT", 2}};
// 0 cewka, 1 ogniwa, 2 tłok, 3 helisa, 4 lawa, 5 strumień
constexpr Role kFaderRoles[] = {{"LFO", 0}, {"RATE", 0}, {"FREQ", 2}, {"RES", 3}, {"PWM", 3}, {"ENV", 1}, {"SUS", 1}, {"SUB", 1}, {"LVL", 1}, {"NOISE", 4}, {"LEVEL", 4}, {"KYBD", 5}, {"DELAY", 5}, {"ATK", 5}, {"DEC", 4}, {"REL", 2}};
}  // namespace

int Bank::pick(double x, double y, const std::string& label, bool knob) {
  const int count = knob ? 5 : 6;
  int want = -1;
  if (knob) { for (const Role& r : kKnobRoles) if (label.find(r.word) != std::string::npos) { want = r.kind; break; } }
  else if (label == "A" || label == "D" || label == "S" || label == "R") want = label == "A" ? 5 : label == "D" ? 4 : label == "S" ? 1 : 2;
  else { for (const Role& r : kFaderRoles) if (label.find(r.word) != std::string::npos) { want = r.kind; break; } }
  if (want < 0) want = 2;
  int Section::*type = knob ? &Section::knob : &Section::fader;
  for (auto it = sections_.rbegin(); it != sections_.rend(); ++it) {
    if (x < it->x || y < it->y || x > it->x + it->w || y > it->y + it->h) continue;
    const bool byRow = knob && it->w < 110.0 && it->h > 3.0 * it->w;
    if (byRow) { for (const auto& r : rows_) if (std::abs(r.first - y) < 6.0) return r.second; }
    else if ((*it).*type >= 0) return (*it).*type;
    int cost[6] = {};
    if (byRow) for (const auto& r : rows_) cost[r.second] += 100;
    for (const Section& s : sections_) {
      if (s.*type < 0) continue;
      // Rząd jednakowych wąskich kanałów (bębny) trzyma jeden wzór.
      if (!byRow && it->w < 110.0 && std::abs(s.y - it->y) < 1.5 && std::abs(s.w - it->w) < 1.5 && std::abs(s.h - it->h) < 1.5) return (*it).*type = s.*type;
      const bool touching = s.x < it->x + it->w + 20.0 && it->x < s.x + s.w + 20.0 && s.y < it->y + it->h + 20.0 && it->y < s.y + s.h + 20.0;
      cost[s.*type] += touching ? 100 : 2;
    }
    cost[want] -= 1;  // przy remisie decyduje rola pierwszej kontrolki
    const int best = int(std::min_element(cost, cost + count) - cost);
    if (byRow) rows_.emplace_back(y, best);
    return (*it).*type = best;
  }
  return want;
}
int Bank::pickKnob(double x, double y, const std::string& label) { return pick(x, y, label, true); }
int Bank::pickFader(double x, double y, const std::string& label) { return pick(x, y, label, false); }

float Bank::padAge(const std::string& id, const std::array<uint32_t, 3>& hits) {
  const auto [it, fresh] = pads_.try_emplace(id, Pad{hits, kPadGlow});
  Pad& p = it->second;
  if (!fresh) for (size_t i = 0; i < 3; ++i) if (hits[i] && hits[i] != p.hits[i]) p.age = 0.0f;
  p.hits = hits;
  return p.age;
}

float Bank::jackOpen(double x, double y, bool plugged) {
  for (Jack& j : jacks_) if (std::abs(j.x - x) < 0.5 && std::abs(j.y - y) < 0.5) { j.plugged = plugged; return j.open; }
  if (jacks_.size() > 64) jacks_.clear();
  const float d = float(std::hypot(x - mouseX_, y - mouseY_));
  jacks_.push_back({x, y, plugged ? 1.0f : 1.0f - sm(16.0f, 74.0f, d), 0.0f, plugged});
  return jacks_.back().open;
}

bool Bank::tick(double dt, double mouseX, double mouseY, bool animate) {
  mouseX_ = mouseX;
  mouseY_ = mouseY;
  bool redraw = false;
  for (Jack& j : jacks_) {
    j.target = j.plugged ? 1.0f : 1.0f - sm(16.0f, 74.0f, float(std::hypot(j.x - mouseX, j.y - mouseY)));
    const float d = j.target - j.open;
    if (std::fabs(d) < 0.01f) { j.open = j.target; continue; }
    j.open += std::clamp(d, -float(dt) * 6.0f, float(dt) * 6.0f);
    redraw = true;
  }
  for (auto& [id, pad] : pads_) if (pad.age < kPadGlow) { pad.age = std::min(kPadGlow, pad.age + float(dt)); redraw = true; }
  if (animate) {
    clock_ = std::fmod(clock_ + std::clamp(dt, 0.0, 0.25), 3.36);
    const int f = int(clock_ / 0.07);
    if (f != frame_) { frame_ = f; phase_ = float(f) / 48.0f; redraw = true; }
  }
  return redraw;
}
}  // namespace VibeVolt::Ui::Nova
