#include "ui.h"
#include <vector>
#include <cmath>
#include <cstdio>
#include <M5Cardputer.h>
#include "theme.h"
#include "plot.h"

using namespace Theme;

static M5Canvas canvas;

#ifndef DISPLAY_ROTATION
#define DISPLAY_ROTATION 1
#endif

void ui::begin() {
  auto& d = M5Cardputer.Display;
  d.setRotation(DISPLAY_ROTATION);
  if (d.width() < d.height()) d.setRotation((DISPLAY_ROTATION + 1) % 4);
  d.setBrightness(120);
  canvas.setColorDepth(16);
  canvas.createSprite(d.width(), d.height());
}

static int pillWidth(const char* t) {
  canvas.setFont(&fonts::efontJA_12);
  return canvas.textWidth(t) + 10;
}

static void pill(int x, const char* t, uint16_t bg, uint16_t fg) {
  int w = pillWidth(t);
  canvas.fillRoundRect(x, 2, w, 14, 7, bg);
  canvas.setFont(&fonts::efontJA_12);
  canvas.setTextColor(fg, bg);
  canvas.setTextDatum(middle_center);
  canvas.drawString(t, x + w / 2, 9);
}

static String fit(String s, int maxW) {
  if (canvas.textWidth(s) <= maxW) return s;
  while (s.length() > 1 && canvas.textWidth(s + "..") > maxW) {
    int idx = s.length() - 1;
    while (idx > 0 && (((unsigned char)s[idx]) & 0xC0) == 0x80) idx--;
    s.remove(idx);
  }
  return s + "..";
}

// ---------- просмотр текстовых таблиц (help/статы) ----------
static void drawView(const State& st) {
  const int W = canvas.width();
  canvas.fillSprite(kBg);
  canvas.fillRect(0, 0, W, 18, kSurface);
  canvas.setFont(&fonts::efontJA_12);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(kAccent, kSurface);
  canvas.drawString(st.viewTitle, 6, 9);
  int total = st.lines.size();
  int last = st.top + 6 < total ? st.top + 6 : total;
  char pos[24];
  snprintf(pos, sizeof(pos), "%d-%d/%d", total ? st.top + 1 : 0, last, total);
  canvas.setTextDatum(middle_right);
  canvas.setTextColor(kDim, kSurface);
  canvas.drawString(pos, W - 6, 9);

  canvas.setFont(&fonts::efontJA_16);
  bool help = st.viewTitle == "Справка";
  for (int k = 0; k < 6; k++) {
    int idx = st.top + k;
    if (idx >= total) break;
    const String& ln = st.lines[idx];
    int y = 22 + k * 18;
    int tab1 = ln.indexOf('\t');
    if (ln.length() && ln[0] == '~') {
      canvas.setTextDatum(top_left);
      canvas.setTextColor(kWarn, kBg);
      canvas.drawString(ln.substring(1), 6, y);
      canvas.drawFastHLine(6, y + 17, W - 16, kSurface);
    } else if (!help && tab1 >= 0) {
      int tab2 = ln.indexOf('\t', tab1 + 1);
      String c0 = ln.substring(0, tab1);
      String c1 = tab2 < 0 ? ln.substring(tab1 + 1) : ln.substring(tab1 + 1, tab2);
      String c2 = tab2 < 0 ? "" : ln.substring(tab2 + 1);
      bool head = (c0 == "x" && c1.startsWith("x-ср"));
      canvas.setTextDatum(top_right);
      canvas.setTextColor(head ? kDim : kText, kBg);
      canvas.drawString(fit(c0, 72), 76, y);
      canvas.setTextColor(head ? kDim : kAccent, kBg);
      canvas.drawString(fit(c1, 76), 156, y);
      canvas.setTextColor(head ? kDim : kText, kBg);
      canvas.drawString(fit(c2, 76), W - 10, y);
    } else {
      int eq = ln.indexOf('=');
      if (!help && eq > 0) {
        String v = fit(ln.substring(eq + 1), 120);
        canvas.setTextDatum(top_right);
        canvas.setTextColor(kAccent, kBg);
        canvas.drawString(v, W - 10, y);
        canvas.setTextDatum(top_left);
        canvas.setTextColor(kDim, kBg);
        canvas.drawString(fit(ln.substring(0, eq), W - 24 - canvas.textWidth(v)), 6, y);
      } else {
        canvas.setTextDatum(top_left);
        canvas.setTextColor(kText, kBg);
        canvas.drawString(fit(ln, W - 16), 6, y);
      }
    }
  }
  if (total > 6) {
    int trackH = 108;
    int thumbH = trackH * 6 / total;
    if (thumbH < 8) thumbH = 8;
    int thumbY = 22 + (trackH - thumbH) * st.top / (total - 6);
    canvas.fillRect(W - 4, 22, 2, trackH, kSurface);
    canvas.fillRect(W - 4, thumbY, 2, thumbH, kAccent);
  }
  canvas.pushSprite(&M5Cardputer.Display, 0, 0);
}

// ---------- форма редактирования формул ----------
static void drawPlotForm(const State& st) {
  const int W = canvas.width();
  const int H = canvas.height();
  canvas.fillSprite(kBg);
  canvas.fillRect(0, 0, W, 18, kSurface);
  canvas.setFont(&fonts::efontJA_12);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(kAccent, kSurface);
  canvas.drawString("Графики (до 5)", 6, 9);

  int n = st.plotCurves.size();
  int y = 22;
  for (int i = 0; i < n; i++) {
    const PlotCurve& c = st.plotCurves[i];
    bool editing = (i == st.plotEditIdx);
    canvas.fillRect(6, y + 4, 10, 10, c.color);
    canvas.setFont(&fonts::efontJA_12);
    canvas.setTextDatum(top_left);

    if (editing) {
      canvas.setTextColor(kAccent, kBg);
      canvas.drawString(st.plotEditRange ? "x:" : "f:", 20, y);
      canvas.setTextColor(kText, kBg);
      String before = st.plotEditBuf.substring(0, st.plotEditCursor);
      String after = st.plotEditBuf.substring(st.plotEditCursor);
      canvas.drawString(before + "_" + after, 20 + canvas.textWidth("f:"), y);
      if (st.plotEditRange) {
        canvas.setTextColor(kDim, kBg);
        canvas.drawString(fit(c.expr, W - 30), 20, y + 12);
      } else if (c.rangeStr.length() > 0) {
        canvas.setTextColor(kDim, kBg);
        canvas.drawString(fit("[" + c.rangeStr + "]", W - 30), 20, y + 12);
      }
    } else {
      canvas.setTextColor(kText, kBg);
      String ex = c.expr.length() ? c.expr : "(пусто)";
      canvas.drawString(fit(ex, W - 100), 20, y);
      if (c.rangeStr.length() > 0) {
        String r = "[" + c.rangeStr + "]";
        canvas.setTextColor(kDim, kBg);
        canvas.drawString(fit(r, 80), W - 10 - canvas.textWidth(fit(r, 80)), y);
      }
    }
    y += 20;
  }

  // Слот "Добавить"
  if (n < 5 && st.plotEditIdx != n) {
    canvas.fillRect(6, y + 4, 10, 10, kSurface);
    canvas.setTextColor(kAccent, kBg);
    canvas.drawString("+ Добавить (Enter)", 20, y);
    y += 20;
  }

  // Подсказка
  canvas.setFont(&fonts::efontJA_12);
  canvas.setTextDatum(bottom_left);
  canvas.setTextColor(kDim, kBg);
  if (st.plotEditIdx >= 0) {
    canvas.drawString("Enter=OK Tab=поле Del=отмена", 6, H - 4);
  } else {
    canvas.drawString("P=график `=назад Del=убрать", 6, H - 4);
  }
  canvas.pushSprite(&M5Cardputer.Display, 0, 0);
}
// Liang-Barsky: отсечение отрезка прямоугольником
static bool clipLineLB(double& x1, double& y1, double& x2, double& y2,
                       double xmin, double ymin, double xmax, double ymax) {
  double dx = x2 - x1, dy = y2 - y1;
  double t0 = 0, t1 = 1;
  double p[4] = {-dx, dx, -dy, dy};
  double q[4] = {x1 - xmin, xmax - x1, y1 - ymin, ymax - y1};
  for (int i = 0; i < 4; i++) {
    if (p[i] == 0) {
      if (q[i] < 0) return false;
    } else {
      double t = q[i] / p[i];
      if (p[i] < 0) { if (t > t1) return false; if (t > t0) t0 = t; }
      else          { if (t < t0) return false; if (t < t1) t1 = t; }
    }
  }
  double ox1 = x1, oy1 = y1;
  x1 = ox1 + t0 * dx; y1 = oy1 + t0 * dy;
  x2 = ox1 + t1 * dx; y2 = oy1 + t1 * dy;
  return true;
}

// ---------- рендер графика ----------
static void drawPlotView(const State& st) {

  const int W = canvas.width();
  const int H = canvas.height();
  const int plotTop = 20;
  const int plotH = H - plotTop;
  const int plotW = W;

  canvas.fillSprite(kBg);

  // Инфо-бар
  canvas.fillRect(0, 0, W, 18, kSurface);
  canvas.setFont(&fonts::efontJA_12);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(kAccent, kSurface);
  char info[64];
  double cellsY = st.plotCells * (double)plotH / (double)plotW;
  snprintf(info, sizeof(info), "x[%.2g,%.2g]",
           st.plotCx - st.plotCells / 2, st.plotCx + st.plotCells / 2);
  canvas.drawString(info, 6, 9);
  canvas.setTextDatum(middle_right);
  canvas.setTextColor(st.deg ? kWarn : kAccent, kSurface);
  snprintf(info, sizeof(info), "%s %.0fкл", st.deg ? "ГРАД" : "РАД", st.plotCells);
  canvas.drawString(info, W - 6, 9);

  auto sx2wx = [&](int sx) {
    return st.plotCx - st.plotCells / 2 + (double)sx / plotW * st.plotCells;
  };
  auto sy2wy = [&](int sy) {
    return st.plotCy + cellsY / 2 - (double)(sy - plotTop) / plotH * cellsY;
  };
  auto wx2sx = [&](double wx) {
    return (int)((wx - st.plotCx + st.plotCells / 2) / st.plotCells * plotW);
  };
  auto wy2sy = [&](double wy) {
    return plotTop + (int)((st.plotCy + cellsY / 2 - wy) / cellsY * plotH);
  };

  // Сетка: выбираем "красивый" шаг
  double step = 1.0;
  while (st.plotCells / step > 20) step *= 2;
  while (st.plotCells / step < 4) step /= 2;

  double wxMin = sx2wx(0);
  double wxMax = sx2wx(plotW);
  double wyMin = sy2wy(plotTop + plotH);
  double wyMax = sy2wy(plotTop);

  // Вертикальные линии
  for (double gx = std::ceil(wxMin / step) * step; gx <= wxMax; gx += step) {
    int sx = wx2sx(gx);
    if (sx < 0 || sx >= W) continue;
    bool isZero = std::fabs(gx) < step * 1e-6;
    canvas.drawFastVLine(sx, plotTop, plotH, isZero ? kDim : kSurface);
  }
  // Горизонтальные
  for (double gy = std::ceil(wyMin / step) * step; gy <= wyMax; gy += step) {
    int sy = wy2sy(gy);
    if (sy < plotTop || sy >= H) continue;
    bool isZero = std::fabs(gy) < step * 1e-6;
    canvas.drawFastHLine(0, sy, W, isZero ? kDim : kSurface);
  }

  // Оси
  {
    int sx = wx2sx(0);
    if (sx >= 0 && sx < W) canvas.drawFastVLine(sx, plotTop, plotH, kDim);
    int sy = wy2sy(0);
    if (sy >= plotTop && sy < H) canvas.drawFastHLine(0, sy, W, kDim);
  }

  // Кривые
  for (int ci = 0; ci < (int)st.plotCurves.size(); ci++) {
    const PlotCurve& c = st.plotCurves[ci];
    if (c.expr.length() == 0) continue;

    plot::Range rng;
    bool hasRange = plot::parseRange(c.rangeStr, rng);

    int prevSx = -1, prevSy = -1;
    for (int sx = 0; sx < W; sx += 2) {
      double wx = sx2wx(sx);
      if (hasRange && !plot::inRange(rng, wx)) { prevSx = -1; continue; }
      bool ok;
      double wy = plot::evalCurve(c, wx, st.deg, &ok);
      if (!ok || !std::isfinite(wy)) { prevSx = -1; continue; }
      int sy = wy2sy(wy);
      if (prevSx >= 0) {
        double cx1 = prevSx, cy1 = prevSy, cx2 = sx, cy2 = sy;
        if (clipLineLB(cx1, cy1, cx2, cy2, 0, plotTop, W - 1, H - 1)) {
          canvas.drawLine((int)cx1, (int)cy1, (int)cx2, (int)cy2, c.color);
        }
      }
      prevSx = sx; prevSy = sy;
    }
  }

  canvas.pushSprite(&M5Cardputer.Display, 0, 0);
}

// ---------- основной draw ----------
void ui::draw(const State& st, bool shift, bool fn) {
  if (st.view) { drawView(st); return; }
  if (st.plotView) { drawPlotView(st); return; }
  if (st.plotForm) { drawPlotForm(st); return; }

  const int W = canvas.width();
  canvas.fillSprite(kBg);

  canvas.fillRect(0, 0, W, 18, kSurface);
  int x = 4;
  const char* a = st.deg ? "ГРАД" : "РАД";
  const char* b = st.frac ? "ДРОБЬ" : "ДЕС";
  pill(x, a, kAccent, kBg);
  x += pillWidth(a) + 4;
  pill(x, b, kBg, kAccent);

  int rx = W - 4;
  static uint32_t lastBat = 0;
  static int bat = 0;
  if (lastBat == 0 || millis() - lastBat > 5000) {
    lastBat = millis();
    bat = M5.Power.getBatteryLevel();
  }
  char bt[8];
  snprintf(bt, sizeof(bt), "%d%%", bat);
  rx -= pillWidth(bt);
  pill(rx, bt, kSurface, kDim);
  if (shift) { rx -= pillWidth("Sh") + 4; pill(rx, "Sh", kWarn, kBg); }
  if (fn) { rx -= pillWidth("Fn") + 4; pill(rx, "Fn", kWarn, kBg); }

  struct Row { String left, right; bool err; };
  std::vector<Row> rows;
  int n = st.history.size();
  for (int i = (n > 3 ? n - 3 : 0); i < n; i++) {
    const Entry& e = st.history[i];
    bool err = e.result.startsWith("Ошибка");
    if (e.result.indexOf(';') < 0) rows.push_back({e.expr, e.result, err});
    else {
      rows.push_back({e.expr, "", false});
      String rest = e.result;
      while (rest.length() > 0) {
        int sc = rest.indexOf(';');
        String line = sc < 0 ? rest : rest.substring(0, sc);
        line.trim();
        rows.push_back({"", line, false});
        if (sc < 0) break;
        rest = rest.substring(sc + 1);
      }
    }
  }
  canvas.setFont(&fonts::efontJA_16);
  int first = rows.size() > 3 ? rows.size() - 3 : 0;
  for (int i = first; i < (int)rows.size(); i++) {
    const Row& r = rows[i];
    int y = 24 + (i - first) * 20;
    String right = fit(r.right, W - 16);
    canvas.setTextDatum(top_right);
    canvas.setTextColor(r.err ? kWarn : kAccent, kBg);
    canvas.drawString(right, W - 8, y);
    int rw = right.length() ? canvas.textWidth(right) : 0;
    canvas.setTextDatum(top_left);
    canvas.setTextColor(kDim, kBg);
    canvas.drawString(fit(r.left, W - 16 - rw - 8), 8, y);
  }

  canvas.fillRoundRect(4, 86, W - 8, 46, 8, kSurface);
  canvas.drawRoundRect(4, 86, W - 8, 46, 8, kAccent);
  canvas.setTextDatum(top_left);
  if (st.input.length() == 0) {
    canvas.setFont(&fonts::efontJA_16);
    canvas.setTextColor(kDim, kSurface);
    canvas.drawString("Введите выражение (help)", 14, 101);
    if ((millis() / 500) % 2) canvas.drawFastVLine(12, 95, 26, kAccent);
  } else {
    canvas.setFont(&fonts::FreeSansBold12pt7b);
    canvas.setTextColor(kText, kSurface);
    int maxW = W - 8 - 20;
    int start = 0;
    while (start < st.cursor && canvas.textWidth(st.input.substring(start, st.cursor)) > maxW - 4) start++;
    int end = st.input.length();
    while (end > st.cursor && canvas.textWidth(st.input.substring(start, end)) > maxW) end--;
    canvas.drawString(st.input.substring(start, end), 14, 97);
    int cx = 14 + canvas.textWidth(st.input.substring(start, st.cursor));
    if ((millis() / 500) % 2) canvas.drawFastVLine(cx, 95, 26, kAccent);
  }
  canvas.pushSprite(&M5Cardputer.Display, 0, 0);
}