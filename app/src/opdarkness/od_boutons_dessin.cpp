// Voir od_boutons_dessin.h. Repris de ds2-nx (app/src/ds2_button_icons.cpp, GPL-3.0) le 2027-01-01 : la compression DXT5, le lettrage et le gris
// des boutons ; propre à ce jeu : la planche, l'effacement des anciennes lettres et les niveaux réduits.
#include "od_boutons_dessin.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <string_view>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include <imstb_truetype.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace opdarkness::boutons {
namespace {

constexpr int kCote = 128, kNiveaux = 8;
constexpr size_t kDds = 556, kPixels = kDds + 128, kTaille = 22556;  // la .cel : table des cases, puis une DDS DXT5 et ses 8 niveaux
constexpr uint64_t kEmpreinte = 0x88B8D856E41D70A1ull;                      // du fichier du disque entier ; un autre est laissé tel quel

struct Image {
  int w = 0, h = 0;
  std::vector<float> px;  // RGBA, 0..255
  Image() = default;
  Image(int w_, int h_) : w(w_), h(h_), px(size_t(w_) * h_ * 4, 0.0f) {}
  float* at(int x, int y) { return &px[(size_t(y) * w + x) * 4]; }
  const float* at(int x, int y) const { return &px[(size_t(y) * w + x) * 4]; }
};

void Rgb565(uint16_t c, float* out) {
  const int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  out[0] = float((r << 3) | (r >> 2));
  out[1] = float((g << 2) | (g >> 4));
  out[2] = float((b << 3) | (b >> 2));
}

// One BC3 block (little-endian bytes) into 16 RGBA texels.
void DecodeBlock(const uint8_t* b, float out[16][4]) {
  const int a0 = b[0], a1 = b[1];
  int pal_a[8] = {a0, a1};
  if (a0 > a1) {
    for (int i = 0; i < 6; ++i) pal_a[2 + i] = ((6 - i) * a0 + (i + 1) * a1) / 7;
  } else {
    for (int i = 0; i < 4; ++i) pal_a[2 + i] = ((4 - i) * a0 + (i + 1) * a1) / 5;
    pal_a[6] = 0;
    pal_a[7] = 255;
  }
  uint64_t abits = 0;
  for (int i = 0; i < 6; ++i) abits |= uint64_t(b[2 + i]) << (8 * i);
  const uint16_t c0 = uint16_t(b[8] | b[9] << 8), c1 = uint16_t(b[10] | b[11] << 8);
  float pal[4][3];
  Rgb565(c0, pal[0]);
  Rgb565(c1, pal[1]);
  for (int c = 0; c < 3; ++c) {
    pal[2][c] = float(int(2 * pal[0][c] + pal[1][c]) / 3);
    pal[3][c] = float(int(pal[0][c] + 2 * pal[1][c]) / 3);
  }
  const uint32_t cbits = uint32_t(b[12]) | uint32_t(b[13]) << 8 | uint32_t(b[14]) << 16 | uint32_t(b[15]) << 24;
  for (int i = 0; i < 16; ++i) {
    const int ci = (cbits >> (2 * i)) & 3;
    out[i][0] = pal[ci][0];
    out[i][1] = pal[ci][1];
    out[i][2] = pal[ci][2];
    out[i][3] = float(pal_a[(abits >> (3 * i)) & 7]);
  }
}

uint16_t To565(const float* c) {
  const int r = std::clamp(int(std::lround(c[0] * 31.0f / 255.0f)), 0, 31);
  const int g = std::clamp(int(std::lround(c[1] * 63.0f / 255.0f)), 0, 63);
  const int b = std::clamp(int(std::lround(c[2] * 31.0f / 255.0f)), 0, 31);
  return uint16_t(r << 11 | g << 5 | b);
}

// The colour half of a BC3 block (always the four-colour mode): endpoints along the main axis of the opaque texels,
// then two rounds of least squares on the chosen indices.
void EncodeColour(const float in[16][4], uint8_t* out) {
  int n = 0;
  float mean[3] = {0, 0, 0};
  bool use[16];
  for (int i = 0; i < 16; ++i) use[i] = in[i][3] > 0.5f;
  for (int i = 0; i < 16; ++i) n += use[i];
  if (n == 0) {
    for (int i = 0; i < 16; ++i) use[i] = true;
    n = 16;
  }
  for (int i = 0; i < 16; ++i)
    if (use[i])
      for (int c = 0; c < 3; ++c) mean[c] += in[i][c] / n;
  float cov[6] = {0, 0, 0, 0, 0, 0};
  for (int i = 0; i < 16; ++i) {
    if (!use[i]) continue;
    const float r = in[i][0] - mean[0], g = in[i][1] - mean[1], b = in[i][2] - mean[2];
    cov[0] += r * r, cov[1] += r * g, cov[2] += r * b, cov[3] += g * g, cov[4] += g * b, cov[5] += b * b;
  }
  float axis[3] = {1, 1, 1};
  for (int k = 0; k < 8; ++k) {
    const float x = cov[0] * axis[0] + cov[1] * axis[1] + cov[2] * axis[2];
    const float y = cov[1] * axis[0] + cov[3] * axis[1] + cov[4] * axis[2];
    const float z = cov[2] * axis[0] + cov[4] * axis[1] + cov[5] * axis[2];
    const float len = std::sqrt(x * x + y * y + z * z);
    if (len < 1e-6f) break;
    axis[0] = x / len, axis[1] = y / len, axis[2] = z / len;
  }
  float lo = 1e9f, hi = -1e9f;
  for (int i = 0; i < 16; ++i) {
    if (!use[i]) continue;
    const float t = (in[i][0] - mean[0]) * axis[0] + (in[i][1] - mean[1]) * axis[1] + (in[i][2] - mean[2]) * axis[2];
    lo = std::min(lo, t), hi = std::max(hi, t);
  }
  float e0[3], e1[3];
  for (int c = 0; c < 3; ++c) {
    e0[c] = std::clamp(mean[c] + axis[c] * hi, 0.0f, 255.0f);
    e1[c] = std::clamp(mean[c] + axis[c] * lo, 0.0f, 255.0f);
  }

  uint16_t best0 = 0, best1 = 0;
  uint32_t best_bits = 0;
  float best_err = 1e30f;
  for (int round = 0; round < 3; ++round) {
    uint16_t c0 = To565(e0), c1 = To565(e1);
    if (c0 < c1) std::swap(c0, c1), std::swap(e0, e1);
    float pal[4][3];
    Rgb565(c0, pal[0]);
    Rgb565(c1, pal[1]);
    for (int c = 0; c < 3; ++c) {
      pal[2][c] = float(int(2 * pal[0][c] + pal[1][c]) / 3);
      pal[3][c] = float(int(pal[0][c] + 2 * pal[1][c]) / 3);
    }
    uint32_t bits = 0;
    float err = 0;
    int idx[16];
    for (int i = 0; i < 16; ++i) {
      int bi = 0;
      float bd = 1e30f;
      const int count = c0 == c1 ? 1 : 4;
      for (int k = 0; k < count; ++k) {
        const float dr = in[i][0] - pal[k][0], dg = in[i][1] - pal[k][1], db = in[i][2] - pal[k][2];
        const float d = dr * dr + dg * dg + db * db;
        if (d < bd) bd = d, bi = k;
      }
      idx[i] = bi;
      bits |= uint32_t(bi) << (2 * i);
      if (use[i]) err += bd;
    }
    if (err < best_err) best_err = err, best0 = c0, best1 = c1, best_bits = bits;
    // Least squares: each texel is w * e0 + (1 - w) * e1 with w from its index.
    static constexpr float kW[4] = {1.0f, 0.0f, 2.0f / 3.0f, 1.0f / 3.0f};
    float aa = 0, ab = 0, bb = 0, ax[3] = {0, 0, 0}, bx[3] = {0, 0, 0};
    for (int i = 0; i < 16; ++i) {
      if (!use[i]) continue;
      const float w = kW[idx[i]], v = 1.0f - w;
      aa += w * w, ab += w * v, bb += v * v;
      for (int c = 0; c < 3; ++c) ax[c] += w * in[i][c], bx[c] += v * in[i][c];
    }
    const float det = aa * bb - ab * ab;
    if (std::fabs(det) < 1e-6f) break;
    for (int c = 0; c < 3; ++c) {
      e0[c] = std::clamp((ax[c] * bb - bx[c] * ab) / det, 0.0f, 255.0f);
      e1[c] = std::clamp((bx[c] * aa - ax[c] * ab) / det, 0.0f, 255.0f);
    }
  }
  out[0] = uint8_t(best0), out[1] = uint8_t(best0 >> 8);
  out[2] = uint8_t(best1), out[3] = uint8_t(best1 >> 8);
  for (int i = 0; i < 4; ++i) out[4 + i] = uint8_t(best_bits >> (8 * i));
}

// The alpha half: the eight-value mode between the extremes, or the six-value mode (with exact 0 and 255) when it is
// closer.
void EncodeAlpha(const float in[16][4], uint8_t* out) {
  int a[16];
  for (int i = 0; i < 16; ++i) a[i] = std::clamp(int(std::lround(in[i][3])), 0, 255);
  auto fit = [&](int a0, int a1, uint64_t& bits) {
    int pal[8] = {a0, a1};
    if (a0 > a1) {
      for (int i = 0; i < 6; ++i) pal[2 + i] = ((6 - i) * a0 + (i + 1) * a1) / 7;
    } else {
      for (int i = 0; i < 4; ++i) pal[2 + i] = ((4 - i) * a0 + (i + 1) * a1) / 5;
      pal[6] = 0, pal[7] = 255;
    }
    int err = 0;
    bits = 0;
    for (int i = 0; i < 16; ++i) {
      int bi = 0, bd = 1 << 30;
      for (int k = 0; k < 8; ++k) {
        const int d = (a[i] - pal[k]) * (a[i] - pal[k]);
        if (d < bd) bd = d, bi = k;
      }
      bits |= uint64_t(bi) << (3 * i);
      err += bd;
    }
    return err;
  };
  int mn = 255, mx = 0, mn6 = 255, mx6 = 0;
  for (int v : a) {
    mn = std::min(mn, v), mx = std::max(mx, v);
    if (v != 0 && v != 255) mn6 = std::min(mn6, v), mx6 = std::max(mx6, v);
  }
  uint64_t bits8 = 0, bits6 = 0;
  const int e8 = fit(mx, mn, bits8);
  if (mn6 > mx6) mn6 = mx6 = mn;
  const int e6 = fit(mn6, mx6, bits6);
  const bool six = e6 < e8;
  out[0] = uint8_t(six ? mn6 : mx), out[1] = uint8_t(six ? mx6 : mn);
  const uint64_t bits = six ? bits6 : bits8;
  for (int i = 0; i < 6; ++i) out[2 + i] = uint8_t(bits >> (8 * i));
}

float Lum(const float* p) { return 0.3f * p[0] + 0.59f * p[1] + 0.11f * p[2]; }

void Hsv(const float* p, float& s, float& v) {
  const float mx = std::max({p[0], p[1], p[2]}), mn = std::min({p[0], p[1], p[2]});
  v = mx / 255.0f;
  s = mx > 0 ? (mx - mn) / mx : 0.0f;
}

// Paints `colour` with `coverage` (0..1) over the pixel, keeping the pixel's own alpha (the art's silhouette).
void Paint(float* p, const float* colour, float coverage) {
  coverage = std::clamp(coverage, 0.0f, 1.0f);
  for (int c = 0; c < 3; ++c) p[c] = p[c] * (1.0f - coverage) + colour[c] * coverage;
}

// The text as a signed distance field at 8x, so that the stroke can be made as bold as the game's letters and the
// outline drawn at an exact width.
struct Lettering {
  static constexpr int kSs = 8;
  int w = 0, h = 0;          // high-resolution size
  float left = 0, top = 0;   // the field's position relative to the ink's left edge and the baseline (high-res pixels)
  float ink_width = 0;       // in output pixels
  float per_px = 1;          // field units per high-resolution pixel
  float embolden = 0;        // output pixels added to each side of the stroke
  std::vector<uint8_t> field;

  // Signed distance in output pixels (positive inside) at a high-resolution point relative to the ink's left edge
  // and the baseline.
  float Distance(float hx, float hy) const {
    const int x = int(std::floor(hx - left)), y = int(std::floor(hy - top));
    if (x < 0 || y < 0 || x >= w || y >= h) return -100.0f;
    return (float(field[size_t(y) * w + x]) - 128.0f) / per_px / kSs;
  }
};

bool MakeLettering(const stbtt_fontinfo& face, const char* text, float cap_px, float stroke_px, Lettering& out) {
  constexpr int ss = Lettering::kSs;
  int x0, y0, x1, y1;
  if (!stbtt_GetCodepointBox(&face, 'H', &x0, &y0, &x1, &y1) || y1 <= 0) return false;
  const int cap_units = y1;
  float scale = cap_px * ss / float(cap_units);
  // How bold the typeface already is: the width of its I. The boldening grows the letters on every side, so the
  // typeface is set that much smaller to keep the white at cap_px.
  int ix0 = 0, iy0 = 0, ix1 = 0, iy1 = 0;
  const bool has_i = stbtt_GetCodepointBox(&face, 'I', &ix0, &iy0, &ix1, &iy1) != 0;
  for (int pass = 0; pass < 2; ++pass) {
    const float stem = has_i ? (ix1 - ix0) * scale / ss : stroke_px;
    out.embolden = std::clamp((stroke_px - stem) * 0.5f, 0.0f, 0.9f);
    scale = (cap_px - 2.0f * out.embolden) * ss / float(cap_units);
  }
  const int pad = int(std::ceil((out.embolden + 3.0f) * ss));
  out.per_px = 120.0f / pad;

  struct Glyph {
    unsigned char* sdf;
    int w, h, xoff, yoff;
    float pen;
  };
  std::vector<Glyph> glyphs;
  float pen = 0;
  float ink_l = 1e9f, ink_r = -1e9f;
  for (const char* c = text; *c; ++c) {
    Glyph g{};
    g.pen = pen;
    g.sdf = stbtt_GetCodepointSDF(&face, scale, *c, pad, 128, out.per_px, &g.w, &g.h, &g.xoff, &g.yoff);
    int advance, bearing;
    stbtt_GetCodepointHMetrics(&face, *c, &advance, &bearing);
    if (stbtt_GetCodepointBox(&face, *c, &x0, &y0, &x1, &y1)) {
      ink_l = std::min(ink_l, pen + x0 * scale);
      ink_r = std::max(ink_r, pen + x1 * scale);
    }
    pen += advance * scale + (c[1] ? stbtt_GetCodepointKernAdvance(&face, c[0], c[1]) * scale : 0.0f);
    // A little air between letters, as in the game's plates (the outline and the boldening eat into it).
    pen += (out.embolden * 2.0f + 0.6f) * ss;
    if (g.sdf) glyphs.push_back(g);
  }
  if (glyphs.empty()) return false;
  float fl = 1e9f, ft = 1e9f, fr = -1e9f, fb = -1e9f;
  for (const Glyph& g : glyphs) {
    fl = std::min(fl, g.pen + g.xoff), ft = std::min(ft, float(g.yoff));
    fr = std::max(fr, g.pen + g.xoff + g.w), fb = std::max(fb, float(g.yoff + g.h));
  }
  out.w = int(std::ceil(fr - fl)) + 1, out.h = int(std::ceil(fb - ft)) + 1;
  out.field.assign(size_t(out.w) * out.h, 0);
  for (const Glyph& g : glyphs) {
    const int gx = int(std::lround(g.pen + g.xoff - fl)), gy = int(std::lround(g.yoff - ft));
    for (int y = 0; y < g.h; ++y)
      for (int x = 0; x < g.w; ++x) {
        uint8_t& d = out.field[size_t(gy + y) * out.w + gx + x];
        d = std::max(d, g.sdf[y * g.w + x]);
      }
    stbtt_FreeSDF(g.sdf, nullptr);
  }
  out.left = fl - ink_l;
  out.top = ft;
  out.ink_width = (ink_r - ink_l) / ss + out.embolden * 2.0f;
  return true;
}


Image Decoder(const uint8_t* d, int large, int haut) {
  Image img(large, haut);
  const int colonnes = std::max(1, large / 4), lignes = std::max(1, haut / 4);
  for (int by = 0; by < lignes; ++by)
    for (int bx = 0; bx < colonnes; ++bx) {
      float t[16][4];
      DecodeBlock(d + size_t(by * colonnes + bx) * 16, t);
      for (int i = 0; i < 16; ++i)
        if (const int x = bx * 4 + (i & 3), y = by * 4 + (i >> 2); x < large && y < haut) std::memcpy(img.at(x, y), t[i], sizeof(t[i]));
    }
  return img;
}

// Recompresse les blocs où `apres` diffère d'`avant`, et eux seuls.
int Encoder(const Image& avant, const Image& apres, uint8_t* d) {
  const int colonnes = std::max(1, avant.w / 4), lignes = std::max(1, avant.h / 4);
  int n = 0;
  for (int by = 0; by < lignes; ++by)
    for (int bx = 0; bx < colonnes; ++bx) {
      float t[16][4];
      bool differe = false;
      for (int i = 0; i < 16; ++i) {
        const int x = std::min(avant.w - 1, bx * 4 + (i & 3)), y = std::min(avant.h - 1, by * 4 + (i >> 2));
        for (int c = 0; c < 4; ++c) {
          t[i][c] = std::clamp(apres.at(x, y)[c], 0.0f, 255.0f);
          differe |= std::fabs(avant.at(x, y)[c] - apres.at(x, y)[c]) > 0.5f;
        }
      }
      if (!differe) continue;
      uint8_t* b = d + size_t(by * colonnes + bx) * 16;
      EncodeAlpha(t, b);
      EncodeColour(t, b + 8);
      ++n;
    }
  return n;
}

// Le niveau suivant : moyenne de 2x2, chaque pixel comptant selon son opacité.
Image Moitie(const Image& g) {
  Image r(std::max(1, g.w / 2), std::max(1, g.h / 2));
  for (int y = 0; y < r.h; ++y)
    for (int x = 0; x < r.w; ++x) {
      float s[4] = {0, 0, 0, 0}, simple[3] = {0, 0, 0};
      for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
          const float* p = g.at(std::min(g.w - 1, x * 2 + i), std::min(g.h - 1, y * 2 + j));
          for (int c = 0; c < 3; ++c) s[c] += p[c] * p[3], simple[c] += p[c] / 4;
          s[3] += p[3];
        }
      for (int c = 0; c < 3; ++c) r.at(x, y)[c] = s[3] > 0 ? s[c] / s[3] : simple[c];
      r.at(x, y)[3] = s[3] / 4;
    }
  return r;
}

struct Case {
  int x, y, cote;      // sur la planche
  int x1, y1, x2, y2;  // l'ancienne marque, dans la case, bords compris
};

// La marque s'en va : sa boîte est remplie d'après son bord (équation de Laplace), ce qui garde le dégradé du bouton.
void Effacer(Image& img, const Case& k) {
  const int l = k.x2 - k.x1 + 1, h = k.y2 - k.y1 + 1;
  for (int c = 0; c < 3; ++c) {
    float bord = 0;
    for (int x = 0; x < l; ++x) bord += img.at(k.x + k.x1 + x, k.y + k.y1 - 1)[c] + img.at(k.x + k.x1 + x, k.y + k.y2 + 1)[c];
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < l; ++x) img.at(k.x + k.x1 + x, k.y + k.y1 + y)[c] = bord / float(2 * l);
    for (int tour = 0; tour < 600; ++tour)
      for (int y = k.y + k.y1; y <= k.y + k.y2; ++y)
        for (int x = k.x + k.x1; x <= k.x + k.x2; ++x)
          img.at(x, y)[c] = (img.at(x - 1, y)[c] + img.at(x + 1, y)[c] + img.at(x, y - 1)[c] + img.at(x, y + 1)[c]) * 0.25f;
  }
}

std::vector<float> Clartes(const Image& img, const Case& k) {
  std::vector<float> v;
  for (int y = 0; y < k.cote; ++y)
    for (int x = 0; x < k.cote; ++x) {
      const float* p = img.at(k.x + x, k.y + y);
      float s, c;
      Hsv(p, s, c);
      if (p[3] > 128 && s > 0.45f) v.push_back(c);
    }
  std::sort(v.begin(), v.end());
  return v;
}

// La bille de couleur devient gris foncé : sa clarté est ramenée, rang pour rang, à celle du A vert, pour quatre boutons du même ton.
void Griser(Image& img, const Case& k, const std::vector<float>& ref) {
  const std::vector<float> siens = Clartes(img, k);
  if (siens.size() < 2 || ref.size() < 2) return;
  for (int y = 0; y < k.cote; ++y)
    for (int x = 0; x < k.cote; ++x) {
      float* p = img.at(k.x + x, k.y + y);
      float s, c;
      Hsv(p, s, c);
      const float poids = std::clamp((s - 0.10f) / 0.25f, 0.0f, 1.0f);
      const float rang = float(std::lower_bound(siens.begin(), siens.end(), c) - siens.begin()) / float(siens.size() - 1);
      const float r = ref[std::min(ref.size() - 1, size_t(std::lround(rang * float(ref.size() - 1))))];
      const float t = ref.back() > ref.front() ? std::clamp((r - ref.front()) / (ref.back() - ref.front()), 0.0f, 1.0f) : 0.5f;
      const float g = 20.0f + 78.0f * t, gris[3] = {g, g, g + 4.0f}, l = Lum(p);
      for (int i = 0; i < 3; ++i) p[i] = l * (1.0f - poids) + gris[i] * poids;
    }
}

// Le texte centré en (cx, cy) de la case ; `contour` : couleur d'un liseré de `epais` pixel (nul : aucun).
bool Ecrire(Image& img, const Case& k, const stbtt_fontinfo& police, const char* texte, float haut, float trait, float cx, float cy,
            const float* couleur, const float* contour, float epais) {
  Lettering t;
  if (!MakeLettering(police, texte, haut, trait, t)) return false;
  const float gauche = float(k.x) + cx - t.ink_width * 0.5f + t.embolden, base = float(k.y) + cy + haut * 0.5f - t.embolden;
  constexpr int ss = Lettering::kSs;
  for (int y = k.y; y < k.y + k.cote; ++y)
    for (int x = k.x; x < k.x + k.cote; ++x) {
      int plein = 0, ligne = 0;
      for (int j = 0; j < ss; ++j)
        for (int i = 0; i < ss; ++i) {
          const float d = t.Distance((float(x) - gauche) * ss + float(i) + 0.5f, (float(y) - base) * ss + float(j) + 0.5f);
          plein += d >= -t.embolden;
          ligne += d >= -(t.embolden + epais);
        }
      if (contour) Paint(img.at(x, y), contour, 0.75f * float(ligne) / (ss * ss));
      Paint(img.at(x, y), couleur, float(plein) / (ss * ss));
    }
  return true;
}

// Le moins (BACK) ou le plus (START).
void Signe(Image& img, const Case& k, bool plus, float cx, float cy, float demi, float barre, const float* couleur) {
  constexpr int ss = 8;
  for (int y = k.y; y < k.y + k.cote; ++y)
    for (int x = k.x; x < k.x + k.cote; ++x) {
      int n = 0;
      for (int j = 0; j < ss; ++j)
        for (int i = 0; i < ss; ++i) {
          const float dx = std::fabs(float(x - k.x) + (float(i) + 0.5f) / ss - cx), dy = std::fabs(float(y - k.y) + (float(j) + 0.5f) / ss - cy);
          n += (dy <= barre / 2 && dx <= demi) || (plus && dx <= barre / 2 && dy <= demi);
        }
      Paint(img.at(x, y), couleur, float(n) / (ss * ss));
    }
}

// Mesuré sur la planche (son empreinte est vérifiée avant).
constexpr Case kA{0, 32, 32, 8, 6, 23, 21}, kB{32, 32, 32, 8, 6, 23, 21}, kX{64, 32, 32, 8, 6, 23, 21}, kY{96, 32, 32, 8, 6, 23, 21};
constexpr Case kPetitB{64, 64, 24, 6, 4, 18, 17}, kPetitA{88, 64, 24, 5, 3, 17, 16};
constexpr Case kStart{0, 64, 32, 9, 6, 24, 23}, kBack{32, 64, 32, 7, 6, 22, 23};
constexpr Case kLB{0, 96, 32, 5, 9, 26, 20}, kRB{32, 96, 32, 4, 9, 26, 20}, kLT{64, 96, 32, 5, 9, 23, 20}, kRT{96, 96, 32, 5, 8, 23, 20};

// Trouvés dans les 2 493 images PTC du jeu décodées (od_ptc_extraire), positions vérifiées en y superposant la bille de la planche.
constexpr Collage kCollages[] = {
    {0xE83195CB1D174839ull, 1069, 213, false},  // tutorial_001
    {0x05DAE36D06517888ull, 993, 246, false},  // tutorial_001e
    {0x1563C522C7A6A4BFull, 311, 177, false},  // tutorial_002
    {0x146C05E31B1B5B06ull, 174, 240, false},  // tutorial_002e
    {0xBB5F61507C5CAB7Dull, 1043, 214, false},  // tutorial_011
    {0x7D755B9BA1EAF5A6ull, 1123, 518, false},  // tutorial_014
    {0x8B7B608E60C76670ull, 1076, 491, false},  // tutorial_014e
    {0x7189ADF0B8073FB1ull, 778, 417, false},  // tutorial_031
    {0xF31BF5B3D8A28173ull, 881, 318, false},  // tutorial_032
    {0xF31BF5B3D8A28173ull, 1025, 182, false},  // tutorial_032
    {0x02F8D82499E728CAull, 889, 347, false},  // tutorial_032e
    {0x02F8D82499E728CAull, 969, 250, false},  // tutorial_032e
    {0xC66665D4B8685304ull, 924, 282, true},  // tutorial_042
    {0xC66665D4B8685304ull, 1043, 247, false},  // tutorial_042
    {0x09B85BD3676E35C1ull, 1140, 306, true},  // tutorial_042e
    {0x09B85BD3676E35C1ull, 1113, 435, false},  // tutorial_042e
    {0x6847479F990044A3ull, 1002, 214, false},  // tutorial_051
    {0xC4B69C0D26D82D64ull, 817, 247, false},  // tutorial_052
    {0xE312A766CCD8BCADull, 972, 180, false},  // tutorial_052e
    {0x6A1C23006DA0DBEFull, 973, 214, false},  // tutorial_062
    {0x6BD9BB751C775CCFull, 313, 146, false},  // tutorial_081
    {0xF01D9BF618BC88A0ull, 1151, 210, false},  // tutorial_091
    {0x9D4074FB33E6A23Bull, 984, 210, false},  // tutorial_092
    {0x4EB119D9D312DB80ull, 867, 257, false},  // tutorial_092e
    {0x0D19F4226B6D7EF8ull, 443, 210, false},  // tutorial_093
    {0x9C61BB8856876D97ull, 1024, 282, true},  // tutorial_102
    {0x9C61BB8856876D97ull, 1172, 247, false},  // tutorial_102
    {0x24D2C98075739B02ull, 1004, 306, true},  // tutorial_102e
    {0x24D2C98075739B02ull, 925, 434, false},  // tutorial_102e
};

// L'écran titre : « Press START button », cinq images DXT5 de 384x128 superposées (texte, halo rouge, trois flammes) dans sop_0002_000.xzp.
// « Press » et « button » se rapprochent (blocs de 4 pixels déplacés tels quels) et un + prend la place de START.
constexpr int kTitreL = 384, kTitreH = 128, kTitreCol = kTitreL / 4, kTitreLig = kTitreH / 4;
constexpr int kFinPress = 31, kDebutButton = 61, kDecale = 10;                        // en colonnes de blocs
constexpr float kPlusX = 184.5f, kPlusY = 62.5f, kPlusDemi = 10.0f, kPlusBarre = 4.6f;  // le centre des capitales ; la barre : la jambe du T
enum class Couche { kTexte, kHalo, kFlammes };
struct ImageTitre {
  const char* nom;
  uint64_t empreinte;  // de la DDS du disque
  Couche couche;
};
constexpr ImageTitre kTitre[] = {
    {"ic_fon0000.dds", 0xABB35FDD56223F28ull, Couche::kTexte},
    {"ic_fon0000c.dds", 0x8CA2B32B1F847F8Cull, Couche::kHalo},
    {"ic_fon0000d.dds", 0x3FD863123728999Eull, Couche::kFlammes},
    {"ic_fon0000e.dds", 0xC4D54B7D7FDEA93Aull, Couche::kFlammes},
    {"ic_fon0000f.dds", 0xF8051E8398C28409ull, Couche::kFlammes},
};

// Distance au bord du + : négative dedans.
float DistancePlus(float x, float y) {
  const float dx = std::fabs(x - kPlusX), dy = std::fabs(y - kPlusY);
  const auto barre = [](float a, float b) {
    const float u = a - kPlusDemi, v = b - kPlusBarre / 2;
    return std::hypot(std::max(u, 0.0f), std::max(v, 0.0f)) + std::min(std::max(u, v), 0.0f);
  };
  return std::min(barre(dx, dy), barre(dy, dx));
}

// L'opacité du halo à cette distance du trait, relevée autour de la jambe du T de START (un point par pixel à partir de 0,5).
float Halo(const float (&points)[7], float d) {
  const float u = std::clamp(d + 0.5f, 0.0f, 6.0f);
  const int i = std::min(5, int(u));
  return points[i] + (points[i + 1] - points[i]) * (u - float(i));
}

void DessinerPlus(Image& img, Couche couche) {
  constexpr float kHaloTexte[7] = {255, 203, 122, 60, 20, 3, 0}, kHaloRouge[7] = {255, 255, 250, 150, 75, 20, 0};
  constexpr float kTrait[3] = {222, 186, 152}, kRouge[3] = {214, 36, 38}, kSombre[3] = {132, 24, 24};
  constexpr int ss = 8;
  for (int y = int(kPlusY) - 20; y < int(kPlusY) + 21; ++y)
    for (int x = int(kPlusX) - 20; x < int(kPlusX) + 21; ++x) {
      const float d = DistancePlus(float(x) + 0.5f, float(y) + 0.5f);
      float* p = img.at(x, y);
      if (couche == Couche::kHalo) {
        if (const float a = Halo(kHaloRouge, d); a > 0) p[0] = kSombre[0], p[1] = kSombre[1], p[2] = kSombre[2], p[3] = a;
        continue;
      }
      int n = 0;
      for (int j = 0; j < ss; ++j)
        for (int i = 0; i < ss; ++i) n += DistancePlus(float(x) + (float(i) + 0.5f) / ss, float(y) + (float(j) + 0.5f) / ss) <= 0;
      const float trait = float(n) / (ss * ss), rouge = (1 - trait) * Halo(kHaloTexte, d) / 255.0f, a = trait + rouge;
      if (a <= 0) continue;
      for (int c = 0; c < 3; ++c) p[c] = (kTrait[c] * trait + kRouge[c] * rouge) / a;
      p[3] = a * 255.0f;
    }
}

// Les flammes de START, gardées autour du + seulement ; celles des deux mots s'éteignent à l'endroit de la coupe.
void FlammesPlus(Image& img, const Image& avant) {
  constexpr int kFondu = 8, gauche = (kFinPress + kDecale) * 4, droite = (kDebutButton - kDecale) * 4;
  for (int y = 0; y < img.h; ++y) {
    for (int i = 0; i < kFondu; ++i) {
      const float f = (float(i) + 0.5f) / kFondu;
      img.at(gauche - 1 - i, y)[3] *= f;
      img.at(droite + i, y)[3] *= f;
    }
    for (int x = gauche - kFondu; x < droite + kFondu; ++x) {
      const float garde = std::clamp((13.0f - DistancePlus(float(x) + 0.5f, float(y) + 0.5f)) / 8.0f, 0.0f, 1.0f);
      const float* q = avant.at(x, y);
      float* p = img.at(x, y);
      if (q[3] * garde > p[3]) p[0] = q[0], p[1] = q[1], p[2] = q[2], p[3] = q[3] * garde;
    }
  }
}

// Les pixels de la Xbox 360 sont en mots de 16 bits inversés.
void Retourner(std::span<uint8_t> d) {
  for (size_t i = 0; i + 1 < d.size(); i += 2) std::swap(d[i], d[i + 1]);
}

int RefaireTitre(std::span<uint8_t> pixels, Couche couche) {
  Retourner(pixels);
  const std::vector<uint8_t> avant(pixels.begin(), pixels.end());
  for (int y = 0; y < kTitreLig; ++y)
    for (int x = 0; x < kTitreCol; ++x) {
      int de = 0;  // le coin de la ligne : vide
      if (x >= kDecale && x < kFinPress + kDecale) de = x - kDecale;
      if (x >= kDebutButton - kDecale && x < kTitreCol - kDecale) de = x + kDecale;
      std::memcpy(&pixels[size_t(y * kTitreCol + x) * 16], &avant[size_t(y * kTitreCol + de) * 16], 16);
    }
  const Image serre = Decoder(pixels.data(), kTitreL, kTitreH);
  Image img = serre;
  if (couche == Couche::kFlammes) {
    FlammesPlus(img, Decoder(avant.data(), kTitreL, kTitreH));
  } else {
    DessinerPlus(img, couche);
  }
  const int n = Encoder(serre, img, pixels.data());
  Retourner(pixels);
  return n;
}

uint32_t Gros32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint32_t Petit32(const uint8_t* p) { return uint32_t(p[3]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0]; }

}  // namespace

int EcranTitre(std::vector<uint8_t>& xzp) {
  // « XUIZ », version, taille, 0, taille de la table, nombre d'entrées ; puis {taille, place, longueur du nom, nom en UTF-16} (gros-boutiste).
  if (xzp.size() < 22 || std::memcmp(xzp.data(), "XUIZ", 4) != 0 || Gros32(&xzp[8]) != xzp.size()) return 0;
  const size_t base = 22 + size_t(Gros32(&xzp[16])), nombre = size_t(xzp[20]) << 8 | xzp[21];
  std::vector<uint8_t> neuf = xzp;
  size_t p = 22;
  int images = 0;
  for (size_t i = 0; i < nombre; ++i) {
    if (p + 9 > xzp.size() || p + 9 + size_t(xzp[p + 8]) * 2 > xzp.size()) return 0;
    const size_t taille = Gros32(&xzp[p]), place = base + Gros32(&xzp[p + 4]), lettres = xzp[p + 8];
    std::string nom;
    for (size_t k = 0; k < lettres; ++k) nom += char(xzp[p + 9 + k * 2 + 1]);
    p += 9 + lettres * 2;
    nom.erase(0, nom.find_last_of("\\/") + 1);
    for (const ImageTitre& t : kTitre) {
      if (nom != t.nom) continue;
      if (taille != 128 + size_t(kTitreCol) * kTitreLig * 16 || place > xzp.size() || taille > xzp.size() - place) return 0;
      if (Empreinte({&xzp[place], taille}) != t.empreinte) return 0;
      if (RefaireTitre({&neuf[place + 128], taille - 128}, t.couche)) ++images;
    }
  }
  if (images != int(std::size(kTitre))) return 0;
  xzp = std::move(neuf);
  return images;
}

int Phrases(std::vector<uint8_t>& liste) {
  // Une table d'adresses (petit-boutiste, la dernière = la taille du fichier), puis les phrases en Shift-JIS finies par un zéro.
  if (liste.size() < 8) return 0;
  const size_t debut = Petit32(liste.data()), nombre = debut / 4;
  if (debut % 4 || nombre < 2 || debut > liste.size() || Petit32(&liste[debut - 4]) != liste.size()) return 0;
  for (size_t i = 0; i + 1 < nombre; ++i)
    if (Petit32(&liste[i * 4]) >= Petit32(&liste[i * 4 + 4])) return 0;
  struct Nom {
    std::string_view xbox, nintendo;
  };
  constexpr Nom kNoms[] = {{"Press START ", "Press \x81\x7B "}, {"Press BACK ", "Press \x81\x7C "}};  // le + et le - larges : plus lisibles
  int n = 0;
  for (size_t i = 0; i + 1 < nombre; ++i) {
    uint8_t* s = &liste[Petit32(&liste[i * 4])];
    const size_t place = Petit32(&liste[i * 4 + 4]) - Petit32(&liste[i * 4]);
    std::string t(reinterpret_cast<const char*>(s), place);
    for (const Nom& k : kNoms) {
      if (t.compare(0, k.xbox.size(), k.xbox) != 0) continue;
      t.replace(0, k.xbox.size(), k.nintendo);
      t.resize(place, '\0');  // plus court : des zéros à la fin, aucune adresse ne bouge
      std::memcpy(s, t.data(), place);
      ++n;
    }
  }
  return n;
}

uint64_t Empreinte(std::span<const uint8_t> octets) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (const uint8_t o : octets) h = (h ^ o) * 0x100000001b3ull;
  return h;
}

int Redessiner(std::vector<uint8_t>& cel, std::span<const uint8_t> police, bool par_position) {
  if (cel.size() != kTaille || Empreinte(cel) != kEmpreinte) return 0;
  stbtt_fontinfo f{};
  if (police.size() < 1024 || !stbtt_InitFont(&f, police.data(), stbtt_GetFontOffsetForIndex(police.data(), 0))) return 0;

  const Image avant = Decoder(&cel[kPixels], kCote, kCote);
  Image img = avant;
  const float blanc[3] = {244, 244, 246}, noir[3] = {12, 12, 14}, grave[3] = {62, 58, 46};
  bool bon = true;

  for (const Case& k : {kA, kB, kX, kY, kPetitB, kPetitA}) Effacer(img, k);
  const std::vector<float> ref = Clartes(img, kA);
  struct Bille {
    Case k;
    const char* lettre;
    const char* en_position;
    float cx, cy;
  };
  for (const Bille& b : {Bille{kA, "A", "B", 15.8f, 14.2f}, Bille{kB, "B", "A", 15.8f, 14.2f}, Bille{kX, "X", "Y", 15.8f, 14.2f},
                         Bille{kY, "Y", "X", 15.8f, 14.2f}, Bille{kPetitB, "B", "A", 12.5f, 11.5f}, Bille{kPetitA, "A", "B", 12.1f, 10.5f}}) {
    Griser(img, b.k, ref);
    const bool petit = b.k.cote < 32;
    bon &= Ecrire(img, b.k, f, par_position ? b.en_position : b.lettre, petit ? 11.0f : 14.0f, petit ? 1.9f : 2.3f, b.cx, b.cy, blanc, noir, 0.8f);
  }

  Effacer(img, kStart);
  Effacer(img, kBack);
  Signe(img, kStart, true, 16.3f, 15.5f, 6.0f, 2.8f, grave);
  Signe(img, kBack, false, 16.7f, 15.5f, 6.0f, 2.8f, grave);

  for (const Case& k : {kLB, kRB, kLT, kRT}) Effacer(img, k);
  bon &= Ecrire(img, kLB, f, "L", 11.0f, 2.3f, 15.5f, 15.0f, grave, nullptr, 0);
  bon &= Ecrire(img, kRB, f, "R", 11.0f, 2.3f, 15.0f, 15.0f, grave, nullptr, 0);
  bon &= Ecrire(img, kLT, f, "ZL", 10.0f, 2.0f, 14.0f, 15.0f, grave, nullptr, 0);
  bon &= Ecrire(img, kRT, f, "ZR", 10.0f, 2.0f, 14.6f, 15.0f, grave, nullptr, 0);
  if (!bon) return 0;

  int blocs = 0;
  size_t o = kPixels;
  Image a = avant, b = img;
  for (int n = 0, cote = kCote; n < kNiveaux; ++n, cote = std::max(1, cote / 2)) {
    const int large = std::max(1, cote / 4);
    if (n) a = Moitie(a), b = Moitie(b);
    blocs += Encoder(a, b, &cel[o]);
    o += size_t(large) * large * 16;
  }
  return blocs;
}

std::vector<Collage> Collages(std::span<const uint8_t> source) {
  std::vector<Collage> r;
  if (source.size() < 4096) return r;
  const uint64_t e = Empreinte(source.first(4096));
  for (const Collage& c : kCollages)
    if (c.page == e) r.push_back(c);
  return r;
}

void Coller(std::span<const uint8_t> cel, bool bleu, std::span<uint8_t> rvb) {
  if (cel.size() != kTaille || rvb.size() != size_t(kCarre) * kCarre * 3) return;
  const Image planche = Decoder(cel.data() + kPixels, kCote, kCote);
  const Case& k = bleu ? kX : kA;
  // Le fond : la boîte de texte, unie ; la moyenne du bord du carré, sans les lettres voisines (claires).
  float fond[3] = {0, 0, 0};
  int n = 0;
  for (int i = 0; i < kCarre * kCarre; ++i) {
    const int x = i % kCarre, y = i / kCarre;
    const uint8_t* p = &rvb[size_t(i) * 3];
    if ((x && y && x < kCarre - 1 && y < kCarre - 1) || std::max({p[0], p[1], p[2]}) > 70) continue;
    for (int c = 0; c < 3; ++c) fond[c] += p[c];
    ++n;
  }
  for (float& f : fond) f = n ? f / float(n) : 46.0f;
  for (int y = 0; y < kCarre; ++y)
    for (int x = 0; x < kCarre; ++x) {
      if (std::hypot(float(x) - 15.0f, float(y) - 15.0f) > 15.6f) continue;  // la bille et son ombre ; les lettres voisines restent
      const float* p = planche.at(k.x + x, k.y + y);
      const float a = p[3] / 255.0f;
      for (int c = 0; c < 3; ++c) rvb[size_t(y * kCarre + x) * 3 + size_t(c)] = uint8_t(std::clamp(fond[c] * (1 - a) + p[c] * a + 0.5f, 0.0f, 255.0f));
    }
}

}  // namespace opdarkness::boutons
