#include "ui.h"
#include <vector>
#include <M5Cardputer.h>
#include "theme.h"

using namespace Theme;

static M5Canvas canvas;

// Поворот экрана: меняется в platformio.ini флагом -DDISPLAY_ROTATION=N (0..3)
#ifndef DISPLAY_ROTATION
#define DISPLAY_ROTATION 1
#endif

void ui::begin() {
  auto& d = M5Cardputer.Display;
  d.setRotation(DISPLAY_ROTATION);
  if (d.width() < d.height()) d.setRotation((DISPLAY_ROTATION + 1) % 4);  // всегда альбомная ориентация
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

// Обрезает строку справа, пока не влезет в maxW
static String fit(String s, int maxW) {
  if (canvas.textWidth(s) <= maxW) return s;
  while (s.length() > 1 && canvas.textWidth(s + "..") > maxW) {
    int idx = s.length() - 1;  // удаляем целый символ UTF-8, а не один байт
    while (idx > 0 && (((unsigned char)s[idx]) & 0xC0) == 0x80) idx--;
    s.remove(idx);
  }
  return s + "..";
}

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

  canvas.setFont(&fonts::efontJA_16);  // шрифт с кириллицей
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
  // полоса прокрутки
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

void ui::draw(const State& st, bool shift, bool fn) {
  if (st.view) {
    drawView(st);
    return;
  }
  const int W = canvas.width();
  canvas.fillSprite(kBg);

  // ---- строка статуса ----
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
  if (shift) {
    rx -= pillWidth("Sh") + 4;
    pill(rx, "Sh", kWarn, kBg);
  }
  if (fn) {
    rx -= pillWidth("Fn") + 4;
    pill(rx, "Fn", kWarn, kBg);
  }

  // ---- история: последние 3 строки (ответы с ';' идут в несколько строк) ----
  struct Row {
    String left, right;
    bool err;
  };
  std::vector<Row> rows;
  int n = st.history.size();
  for (int i = (n > 3 ? n - 3 : 0); i < n; i++) {
    const Entry& e = st.history[i];
    bool err = e.result.startsWith("Ошибка");
    if (e.result.indexOf(';') < 0) {
      rows.push_back({e.expr, e.result, err});
    } else {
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

  // ---- поле ввода ----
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