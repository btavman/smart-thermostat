// canvas.h — small anti-aliased drawing layer that renders the screen one strip at a time.
// A full 360x360 picture needs 259 KB, more than this ESP32 has. Each strip needs only 17 KB.
// Plain C++ with no Arduino calls, so the screens can also be previewed on a PC.
#pragma once
#include <stdint.h>
#include <math.h>
#include <initializer_list>
#ifdef ARDUINO
#include <Arduino.h>
#else
#define PROGMEM
#endif

struct Glyph { uint32_t off; uint8_t w, h; int8_t x, y; uint8_t adv; };   // y is measured from the cap line
struct Font  { const uint8_t *bits; const Glyph *glyphs; uint8_t cap; };
struct Icon  { const uint8_t *bits; uint8_t w, h; };

constexpr int SCREEN = 360, STRIP_H = 24;
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
enum class Align : uint8_t { Left, Center, Right };

#define DEG "\x7f"   // degree sign in our fonts

class Canvas {
public:
  uint16_t buf[SCREEN * STRIP_H];
  int top = 0;                                  // first screen row of the current strip

  void start(int y, uint16_t bg) {
    top = y;
    for (uint16_t &p : buf) p = bg;
  }

  void blend(int x, int y, uint16_t c, float a) {
    if (a >= 0.99f) put(x, y, c, 32);
    else if (a > 0.01f) put(x, y, c, (int)(a * 32.0f + 0.5f));
  }

  void rect(int x, int y, int w, int h, uint16_t c) {
    const int y0 = y > top ? y : top, y1 = y + h < top + STRIP_H ? y + h : top + STRIP_H;
    for (int py = y0; py < y1; py++) for (int px = x; px < x + w; px++) put(px, py, c, 32);
  }

  void circle(float cx, float cy, float r, uint16_t c) { pill(cx - r, cy - r, 2 * r, 2 * r, c); }

  // Rectangle with fully round ends
  void pill(float x, float y, float w, float h, uint16_t c) {
    int y0 = lo(y - 1), y1 = hi(y + h + 1);
    float r = h / 2, xa = x + r, xb = x + w - r, cy = y + r;
    for (int py = y0; py < y1; py++) {
      float dy = py + 0.5f - cy;
      for (int px = (int)x - 1; px <= (int)(x + w) + 1; px++) {
        float fx = px + 0.5f, dx = fx < xa ? xa - fx : (fx > xb ? fx - xb : 0);
        blend(px, py, c, clamp01(r - sqrtf(dx * dx + dy * dy) + 0.5f));
      }
    }
  }

  // Ring or arc centred on the screen. Angles in degrees, clockwise, 0 = top.
  void ring(float rIn, float rOut, float a0, float a1, uint16_t c) {
    const float C = SCREEN / 2.0f;
    const bool full = a1 - a0 >= 360;
    const float mid = (a0 + a1) / 2, half = (a1 - a0) / 2;
    int y0 = lo(C - rOut - 1), y1 = hi(C + rOut + 1);
    for (int py = y0; py < y1; py++) {
      float dy = py + 0.5f - C;
      float outer = chord(rOut + 1, dy), hole = chord(rIn - 1, dy) - 2;
      int skipFrom = hole > 1 ? (int)ceilf(C - hole) : 1, skipTo = hole > 1 ? (int)(C + hole) : 0;
      for (int px = (int)(C - outer); px <= (int)(C + outer); px++) {
        if (px >= skipFrom && px < skipTo) px = skipTo;        // jump over the empty middle
        float dx = px + 0.5f - C;
        float d = sqrtf(dx * dx + dy * dy);
        float a = clamp01(rOut - d + 0.5f), b = clamp01(d - rIn + 0.5f);
        if (b < a) a = b;
        if (a <= 0) continue;
        if (!full) {
          float ang = atan2f(dx, -dy) * 57.29578f - mid;
          while (ang > 180) ang -= 360;
          while (ang < -180) ang += 360;
          a *= clamp01((half - fabsf(ang)) * d * 0.0174533f + 0.5f);
        }
        blend(px, py, c, a);
      }
    }
    if (!full) for (float e : {a0, a1}) {                      // round ends
      float m = (rIn + rOut) / 2, t = e * 0.0174533f;
      circle(C + m * sinf(t), C - m * cosf(t), (rOut - rIn) / 2, c);
    }
  }

  void icon(const Icon &i, int cx, int cy, uint16_t c) { mask(i.bits, i.w, i.h, cx - i.w / 2, cy - i.h / 2, c); }

  static int width(const Font &f, const char *s) {
    int w = 0;
    for (; *s; s++) w += glyph(f, *s).adv;
    return w;
  }

  // cy is the middle of the capital letters / digits
  void text(const Font &f, const char *s, int x, int cy, Align al, uint16_t c) {
    if (al != Align::Left) { int w = width(f, s); x -= (al == Align::Center) ? w / 2 : w; }
    int y = cy - f.cap / 2;
    for (; *s; s++) {
      const Glyph &g = glyph(f, *s);
      if (g.w) mask(f.bits + g.off, g.w, g.h, x + g.x, y + g.y, c);
      x += g.adv;
    }
  }

private:
  static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
  static float chord(float r, float dy) { float q = r * r - dy * dy; return q > 0 ? sqrtf(q) : 0; }
  int lo(float y) const { int v = (int)floorf(y); return v > top ? v : top; }
  int hi(float y) const { int v = (int)ceilf(y); return v < top + STRIP_H ? v : top + STRIP_H; }

  static const Glyph &glyph(const Font &f, char ch) {
    uint8_t u = (uint8_t)ch;
    return f.glyphs[(u < 32 || u > 127) ? 0 : u - 32];
  }

  void put(int x, int y, uint16_t c, int a) {   // a: 0..32
    if (x < 0 || x >= SCREEN || y < top || y >= top + STRIP_H) return;
    uint16_t &p = buf[(y - top) * SCREEN + x];
    if (a >= 32) { p = c; return; }
    uint32_t b = (p | ((uint32_t)p << 16)) & 0x07E0F81F, f = (c | ((uint32_t)c << 16)) & 0x07E0F81F;
    uint32_t r = ((f * a + b * (32 - a)) >> 5) & 0x07E0F81F;
    p = (uint16_t)(r | (r >> 16));
  }

  void mask(const uint8_t *bits, int w, int h, int x, int y, uint16_t c) {
    const int stride = (w + 1) / 2;
    for (int r = 0; r < h; r++) {
      int py = y + r;
      if (py < top) continue;
      if (py >= top + STRIP_H) break;
      const uint8_t *row = bits + r * stride;
      for (int i = 0; i < w; i++) {
        uint8_t v = (i & 1) ? row[i / 2] & 15 : row[i / 2] >> 4;
        if (v) put(x + i, py, c, v == 15 ? 32 : v * 2 + 1);
      }
    }
  }
};
