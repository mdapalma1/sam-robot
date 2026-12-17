// SAM-simulator: nep-scherm (128x64) met dezelfde tekenfuncties die ogen.h gebruikt, plus een mini-Arduino.
// Alleen om op een gewone computer plaatjes van de ogen te maken; niet voor de robot zelf.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>
#include <algorithm>

#ifndef PI
#define PI 3.14159265358979f
#endif
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))

extern uint32_t SIM_MS;
inline uint32_t millis() { return SIM_MS; }
inline long random(long n) { return n > 0 ? (long)(rand() % n) : 0; }
inline long random(long a, long b) { return b > a ? a + (long)(rand() % (b - a)) : a; }
template <class A, class B> inline typename std::common_type<A, B>::type min(A a, B b) { return a < b ? a : b; }
template <class A, class B> inline typename std::common_type<A, B>::type max(A a, B b) { return a > b ? a : b; }
template <class T, class L, class H> inline T constrain(T x, L lo, H hi) { return x < (T)lo ? (T)lo : (x > (T)hi ? (T)hi : x); }

class String {
 public:
  std::string s;
  String() {}
  String(const char *c) : s(c ? c : "") {}
  String(const std::string &x) : s(x) {}
  String(int v) : s(std::to_string(v)) {}
  String(unsigned v) : s(std::to_string(v)) {}
  String(long v) : s(std::to_string(v)) {}
  unsigned length() const { return (unsigned)s.size(); }
  String substring(unsigned a) const { return a < s.size() ? String(s.substr(a)) : String(); }
  String substring(unsigned a, unsigned b) const { if (a > s.size()) return String(); return String(s.substr(a, (b > a ? b - a : 0))); }
  int lastIndexOf(char c, unsigned from) const { if (s.empty()) return -1; size_t p = s.rfind(c, from); return p == std::string::npos ? -1 : (int)p; }
  int indexOf(char c) const { size_t p = s.find(c); return p == std::string::npos ? -1 : (int)p; }
  void trim() { size_t a = s.find_first_not_of(" \t\r\n"); if (a == std::string::npos) { s.clear(); return; } size_t b = s.find_last_not_of(" \t\r\n"); s = s.substr(a, b - a + 1); }
  long toInt() const { return atol(s.c_str()); }
  const char *c_str() const { return s.c_str(); }
  char operator[](unsigned i) const { return i < s.size() ? s[i] : 0; }
  bool operator==(const String &o) const { return s == o.s; }
  bool operator!=(const String &o) const { return s != o.s; }
  bool operator==(const char *o) const { return s == o; }
  bool operator!=(const char *o) const { return s != o; }
  String operator+(const String &o) const { return String(s + o.s); }
  String &operator+=(const String &o) { s += o.s; return *this; }
};
inline bool operator==(const char *a, const String &b) { return b == a; }

#define SSD1306_BLACK 0
#define SSD1306_WHITE 1
#define SSD1306_INVERSE 2
#define SSD1306_SWITCHCAPVCC 2
#include "glcdfont.c"   // 5x7-letters uit Adafruit GFX (BSD), door de workflow erbij gezet

class Adafruit_SSD1306 {
 public:
  uint8_t px[64][128];
  int cx = 0, cy = 0, tsize = 1, tcol = 1;
  Adafruit_SSD1306(int = 128, int = 64, void * = nullptr, int = -1) { clearDisplay(); }
  void clearDisplay() { memset(px, 0, sizeof(px)); }
  void display() {}
  void setTextWrap(bool) {}
  void setTextSize(int s) { tsize = s < 1 ? 1 : s; }
  void setTextColor(int c) { tcol = c; }
  void setCursor(int x, int y) { cx = x; cy = y; }
  bool getPixel(int x, int y) { return x >= 0 && x < 128 && y >= 0 && y < 64 && px[y][x]; }
  void drawPixel(int x, int y, int c) {
    if (x < 0 || x >= 128 || y < 0 || y >= 64) return;
    if (c == SSD1306_INVERSE) px[y][x] ^= 1; else px[y][x] = c ? 1 : 0;
  }
  void hLijn(int x, int y, int w, int c) { for (int i = 0; i < w; i++) drawPixel(x + i, y, c); }
  void drawFastHLine(int x, int y, int w, int c) { hLijn(x, y, w, c); }
  void drawFastVLine(int x, int y, int h, int c) { for (int j = 0; j < h; j++) drawPixel(x, y + j, c); }
  void fillScreen(int c) { for (int y = 0; y < 64; y++) hLijn(0, y, 128, c); }
  void fillRect(int x, int y, int w, int h, int c) { for (int j = 0; j < h; j++) hLijn(x, y + j, w, c); }
  void drawRect(int x, int y, int w, int h, int c) {
    hLijn(x, y, w, c); hLijn(x, y + h - 1, w, c);
    for (int j = 1; j < h - 1; j++) { drawPixel(x, y + j, c); drawPixel(x + w - 1, y + j, c); }
  }
  void drawLine(int x0, int y0, int x1, int y1, int c) {          // Bresenham
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
      drawPixel(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }
  void drawCircle(int x0, int y0, int r, int c) {
    // elk punt maar één keer (belangrijk voor INVERSE)
    bool gezet[129][129] = {};
    for (int i = 0; i < 360 * 4; i++) {
      float h = i * PI / 720;
      int x = (int)lroundf(r * cosf(h)), y = (int)lroundf(r * sinf(h));
      if (abs(x) <= 64 && abs(y) <= 64 && !gezet[x + 64][y + 64]) { gezet[x + 64][y + 64] = true; drawPixel(x0 + x, y0 + y, c); }
    }
  }
  void fillCircle(int x0, int y0, int r, int c) {
    for (int y = -r; y <= r; y++) { int w = (int)floorf(sqrtf((float)(r * r - y * y)) + .5f); hLijn(x0 - w, y0 + y, 2 * w + 1, c); }
  }
  bool inRond(int x, int y, int w, int h, int r, int px_, int py_) {
    if (px_ < x || px_ >= x + w || py_ < y || py_ >= y + h) return false;
    int ax = px_ < x + r ? x + r : (px_ > x + w - 1 - r ? x + w - 1 - r : px_);
    int ay = py_ < y + r ? y + r : (py_ > y + h - 1 - r ? y + h - 1 - r : py_);
    int dx = px_ - ax, dy = py_ - ay;
    return dx * dx + dy * dy <= r * r;
  }
  void fillRoundRect(int x, int y, int w, int h, int r, int c) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) if (inRond(x, y, w, h, r, i, j)) drawPixel(i, j, c);
  }
  void drawRoundRect(int x, int y, int w, int h, int r, int c) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++)
      if (inRond(x, y, w, h, r, i, j) && !(inRond(x, y, w, h, r, i - 1, j) && inRond(x, y, w, h, r, i + 1, j) &&
                                         inRond(x, y, w, h, r, i, j - 1) && inRond(x, y, w, h, r, i, j + 1))) drawPixel(i, j, c);
  }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, int c) {
    int minx = std::min(x0, std::min(x1, x2)), maxx = std::max(x0, std::max(x1, x2));
    int miny = std::min(y0, std::min(y1, y2)), maxy = std::max(y0, std::max(y1, y2));
    auto kant = [](int ax, int ay, int bx, int by, int px_, int py_) { return (bx - ax) * (py_ - ay) - (by - ay) * (px_ - ax); };
    for (int y = miny; y <= maxy; y++) for (int x = minx; x <= maxx; x++) {
      int a = kant(x0, y0, x1, y1, x, y), b = kant(x1, y1, x2, y2, x, y), d = kant(x2, y2, x0, y0, x, y);
      if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) drawPixel(x, y, c);
    }
  }
  void teken_letter(char ch) {
    unsigned char u = (unsigned char)ch;
    for (int i = 0; i < 5; i++) {
      uint8_t kol = font[u * 5 + i];
      for (int j = 0; j < 8; j++) if (kol & (1 << j)) fillRect(cx + i * tsize, cy + j * tsize, tsize, tsize, tcol);
    }
    cx += 6 * tsize;
  }
  void print(const char *t) { for (; *t; t++) teken_letter(*t); }
  void print(const String &t) { print(t.c_str()); }
  void print(int v) { print(std::to_string(v).c_str()); }
};
