#include <M5Cardputer.h>
#include <Preferences.h>
#include "theme.h"
#include "engine.h"
#include "state.h"
#include "ui.h"
#include "plot.h"

#include <vector>
#include <stdint.h>
#include <ctype.h>

static State st;
static int recallIdx = 0;

static Preferences prefs;

static std::vector<uint16_t> previousKeys;

static bool prevDel = false;
static bool prevEnter = false;
static bool prevTab = false;
static bool prevOpt = false;

static bool prevUp = false;
static bool prevDown = false;
static bool prevLeft = false;
static bool prevRight = false;

static uint16_t keyPositionCode(const auto& pos) {
  return ((uint16_t)pos.y << 8) | (uint16_t)pos.x;
}

static bool containsCode(const std::vector<uint16_t>& list, uint16_t code) {
  for (uint16_t v : list) if (v == code) return true;
  return false;
}

// Физическая клавиша Del в правом верхнем углу приходит как '*'
static bool isDelPhysical(const auto& pos, char c) {
  return c == '*' && pos.y == 0 && pos.x >= 12;
}

static bool isBackspaceChar(char c) {
  return c == 8 || c == 127;
}

static void insertChar(char c) {
  st.input = st.input.substring(0, st.cursor) + String(c) + st.input.substring(st.cursor);
  st.cursor++;
}

static void insertStr(const char* t) { while (*t) insertChar(*t++); }

static void backspace() {
  if (st.cursor > 0) {
    st.input.remove(st.cursor - 1, 1);
    st.cursor--;
  }
}

static void openView(const String& text) {
  st.lines.clear();
  st.top = 0;
  int pos = 0;
  bool first = true;
  while (pos <= (int)text.length()) {
    int nl = text.indexOf('\n', pos);
    String line = nl < 0 ? text.substring(pos) : text.substring(pos, nl);
    if (first) st.viewTitle = line;
    else st.lines.push_back(line);
    first = false;
    if (nl < 0) break;
    pos = nl + 1;
  }
  st.view = true;
}

static void submit() {
  if (st.input.length() == 0) return;

  String lower = st.input;
  lower.toLowerCase();
  lower.trim();
  if (lower == "plot" || lower == "graph") {
    st.plotForm = true;
    st.plotView = false;
    st.view = false;
    st.plotEditIdx = -1;
    st.plotCurves.clear();
    st.plotCx = 0;
    st.plotCy = 0;
    st.plotCells = 20;
    st.plotEditCursor = 0;
    st.input = "";
    st.cursor = 0;
    return;
  }

  String r = evalExpr(st.input, st.deg, st.frac);
  if (r.length() > 0 && r[0] == '@') {
    openView(r.substring(1));
    r = "[таблица]";
  }
  st.history.push_back({st.input, r});
  if (st.history.size() > 20) st.history.erase(st.history.begin());
  st.input = "";
  st.cursor = 0;
  recallIdx = st.history.size();
}

static void recall(int dir) {
  int n = st.history.size();
  if (n == 0) return;
  recallIdx += dir;
  if (recallIdx < 0) recallIdx = 0;
  if (recallIdx >= n) { recallIdx = n; st.input = ""; }
  else st.input = st.history[recallIdx].expr;
  st.cursor = st.input.length();
}

static void handleCtrl(char c) {
  c = (char)tolower((unsigned char)c);
  switch (c) {
    case 'r': insertStr("sqrt("); break;
    case 'q': insertStr("quad("); break;
    case 's': insertStr("^2"); break;
    case 'c': insertStr("^3"); break;
    case 'x': insertStr("^(-1)"); break;
    case 'p': insertStr("pi"); break;
    case 'l': insertStr("ln("); break;
    case 't': insertStr("tan("); break;
    case 'g': insertStr("log("); break;
    case 'e': insertStr("exp("); break;
    case 'a': insertStr("abs("); break;
    case 'b': insertStr("conv("); break;
    case 'n': insertStr("not "); break;
    case 'j': insertStr("and "); break;
    case 'k': insertStr("or "); break;
    case 'm': insertStr("xor "); break;
    case 'h': {
      st.themeIdx = (st.themeIdx + 1) % Theme::THEME_COUNT;
      prefs.putInt("theme", st.themeIdx);
      break;
    }
  }
}

static void startEdit(int idx) {
  if (idx < (int)st.plotCurves.size()) {
    st.plotEditIdx = idx;
    st.plotEditBuf = st.plotCurves[idx].expr;
    st.plotEditRange = false;
    st.plotEditCursor = st.plotEditBuf.length();
  } else if (idx == (int)st.plotCurves.size() && idx < 5) {
    PlotCurve c;
    c.expr = "";
    c.rangeStr = "";
    c.color = plot::curveColor(idx);
    st.plotCurves.push_back(c);
    st.plotEditIdx = idx;
    st.plotEditBuf = "";
    st.plotEditRange = false;
    st.plotEditCursor = 0;
  }
}

static void finishEdit(bool save) {
  if (st.plotEditIdx < 0) return;
  if (save) {
    if (st.plotEditRange) {
      st.plotCurves[st.plotEditIdx].rangeStr = st.plotEditBuf;
      st.plotEditBuf = st.plotCurves[st.plotEditIdx].expr;
      st.plotEditCursor = st.plotEditBuf.length();
      st.plotEditRange = false;
    } else {
      st.plotCurves[st.plotEditIdx].expr = st.plotEditBuf;
      st.plotEditIdx = -1;
      st.plotEditBuf = "";
      st.plotEditCursor = 0;
    }
  } else {
    if (st.plotCurves[st.plotEditIdx].expr.length() == 0) {
      st.plotCurves.erase(st.plotCurves.begin() + st.plotEditIdx);
    }
    st.plotEditIdx = -1;
    st.plotEditBuf = "";
    st.plotEditCursor = 0;
    st.plotEditRange = false;
  }
}


void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  prefs.begin("calc", false);
  st.themeIdx = prefs.getInt("theme", 0);
  if (st.themeIdx < 0 || st.themeIdx >= Theme::THEME_COUNT) st.themeIdx = 0;
  ui::begin();
}

void loop() {
  M5Cardputer.update();
  auto& kb = M5Cardputer.Keyboard;
  auto s = kb.keysState();

  bool dirty = false;
  std::vector<uint16_t> currentKeys, newKeys;
  const auto& keyList = kb.keyList();
  for (const auto& pos : keyList) {
    uint16_t code = keyPositionCode(pos);
    currentKeys.push_back(code);
    if (!containsCode(previousKeys, code)) newKeys.push_back(code);
  }
  previousKeys = currentKeys;

  // ---- Del: единый детектор с fallback на '*', 8, 127 ----
  // Работает во ВСЕХ режимах — на главном, в форме, в редакторе.
  bool delNow = s.del;
  if (!delNow) {
    for (const auto& pos : keyList) {
      char c = (char)kb.getKey(pos);
      if (isBackspaceChar(c)) { delNow = true; break; }
      if (isDelPhysical(pos, c)) { delNow = true; break; }
    }
  }
  bool delPressed = delNow && !prevDel;
  prevDel = delNow;

  bool enterPressed = s.enter && !prevEnter;
  bool tabPressed = s.tab && !prevTab;
  bool optPressed = s.opt && !prevOpt;
  prevEnter = s.enter; prevTab = s.tab; prevOpt = s.opt;

  // ---- Стрелки: Fn + ; , . / ----
  bool upNow = false, downNow = false, leftNow = false, rightNow = false;
  if (s.fn) {
    for (char c : s.word) {
      if (c == ';') upNow = true;
      else if (c == ',') leftNow = true;
      else if (c == '.') downNow = true;
      else if (c == '/') rightNow = true;
    }
  }
  bool upPressed = upNow && !prevUp;
  bool downPressed = downNow && !prevDown;
  bool leftPressed = leftNow && !prevLeft;
  bool rightPressed = rightNow && !prevRight;
  prevUp = upNow; prevDown = downNow; prevLeft = leftNow; prevRight = rightNow;

  bool g0 = M5Cardputer.BtnA.wasPressed();

  bool tickPressed = false;
  for (const auto& pos : keyList) {
    char c = (char)kb.getKey(pos);
    if (c == '`') tickPressed = true;
  }

  if (st.view) {
    if (upPressed) st.top--;
    if (downPressed) st.top++;
    if (leftPressed) st.top -= 5;
    if (rightPressed) st.top += 5;
    if (enterPressed || delPressed || tabPressed || g0 || tickPressed) {
      st.view = false;
    }
    int maxTop = (int)st.lines.size() - 6;
    if (maxTop < 0) maxTop = 0;
    if (st.top > maxTop) st.top = maxTop;
    if (st.top < 0) st.top = 0;
    dirty = true;
  }
  else if (st.plotView) {
    // Движение: plain ; , . / без Fn
    // Zoom: Q (отдалить) / W (приблизить)
    double stepX = st.plotCells * 0.1;
    double cellsY = st.plotCells * 135.0 / 240.0;
    double stepY = cellsY * 0.1;

    // Пока Fn зажат — вообще ничего не делаем (защита от глюков Fn-слоя)
    if (!s.fn) {
      for (const auto& pos : keyList) {
        if (!containsCode(newKeys, keyPositionCode(pos))) continue;
        char c = (char)kb.getKey(pos);
        if (c == ';') { st.plotCy += stepY; dirty = true; }
        else if (c == ',') { st.plotCx -= stepX; dirty = true; }
        else if (c == '.') { st.plotCy -= stepY; dirty = true; }
        else if (c == '/') { st.plotCx += stepX; dirty = true; }
        else if (c == 'q' || c == 'Q') { st.plotCells /= 1.3; dirty = true; }
        else if (c == 'w' || c == 'W') { st.plotCells *= 1.3; dirty = true; }
      }
    }

    if (st.plotCells < 2) st.plotCells = 2;
    if (st.plotCells > 200) st.plotCells = 200;

    if (enterPressed || g0 || tickPressed) {
      st.plotView = false;
      st.plotForm = true;
    }
    if (optPressed) st.deg = !st.deg;

    if (tabPressed && st.plotCurves.size() == 1) {
      const PlotCurve& c = st.plotCurves[0];
      double xmin = st.plotCx - st.plotCells / 2;
      double xmax = st.plotCx + st.plotCells / 2;
      std::vector<String> lines = plot::analyzeCurve(c, st.deg, xmin, xmax);
      st.viewTitle = "Статистика";
      st.lines = lines;
      st.top = 0;
      st.view = true;
    }
    dirty = true;
  }
  else if (st.plotForm) {
    if (st.plotEditIdx >= 0) {
      // ---- Режим редактирования поля ----
      // Курсор: Fn+стрелки влево/вправо
      if (leftPressed && st.plotEditCursor > 0) { st.plotEditCursor--; dirty = true; }
      if (rightPressed && st.plotEditCursor < (int)st.plotEditBuf.length()) { st.plotEditCursor++; dirty = true; }

      for (const auto& pos : keyList) {
        if (!containsCode(newKeys, keyPositionCode(pos))) continue;
        char c = (char)kb.getKey(pos);
        if (isBackspaceChar(c)) continue;
        if (isDelPhysical(pos, c)) continue;
        if (s.enter) continue;
        if (s.fn || s.ctrl) continue;
        if (c < 32 || c > 126) continue;
        st.plotEditBuf = st.plotEditBuf.substring(0, st.plotEditCursor) + String(c) + st.plotEditBuf.substring(st.plotEditCursor);
        st.plotEditCursor++;
        dirty = true;
      }
      if (delPressed) {
        if (st.plotEditCursor > 0) {
          st.plotEditBuf.remove(st.plotEditCursor - 1, 1);
          st.plotEditCursor--;
        }
        dirty = true;
      }
      if (tabPressed) {
        if (!st.plotEditRange) {
          st.plotCurves[st.plotEditIdx].expr = st.plotEditBuf;
          st.plotEditBuf = st.plotCurves[st.plotEditIdx].rangeStr;
          st.plotEditCursor = st.plotEditBuf.length();
          st.plotEditRange = true;
        } else {
          st.plotCurves[st.plotEditIdx].rangeStr = st.plotEditBuf;
          st.plotEditBuf = st.plotCurves[st.plotEditIdx].expr;
          st.plotEditCursor = st.plotEditBuf.length();
          st.plotEditRange = false;
        }
        dirty = true;
      }
      if (enterPressed) { finishEdit(true); dirty = true; }
      if (tickPressed) { finishEdit(false); dirty = true; }
      if (g0) { finishEdit(false); dirty = true; }
    } else {
      // ---- Список слотов ----
      static int sel = 0;
      int total = st.plotCurves.size() + (st.plotCurves.size() < 5 ? 1 : 0);
      if (sel >= total) sel = total > 0 ? total - 1 : 0;
      if (sel < 0) sel = 0;

      // Fn+стрелки
      if (upPressed && sel > 0) sel--;
      if (downPressed && sel < total - 1) sel++;

      // Plain-символы: ';' = вверх, '.' = вниз, 'P' = график
      for (const auto& pos : keyList) {
        if (!containsCode(newKeys, keyPositionCode(pos))) continue;
        char c = (char)kb.getKey(pos);
        if (s.fn || s.ctrl) continue;
        if (c == ';' && sel > 0) { sel--; dirty = true; }
        else if (c == '.' && sel < total - 1) { sel++; dirty = true; }
        else if ((c == 'p' || c == 'P') && st.plotCurves.size() > 0) {
          st.plotForm = false;
          st.plotView = true;
          dirty = true;
        }
      }
      if (enterPressed && sel < total) { startEdit(sel); dirty = true; }
      if (delPressed && sel < (int)st.plotCurves.size()) {
        st.plotCurves.erase(st.plotCurves.begin() + sel);
        if (sel >= (int)st.plotCurves.size()) sel = st.plotCurves.size();
        dirty = true;
      }
      if (tickPressed || g0) { st.plotForm = false; dirty = true; }
    }
  }
  else {
    // ---- Основной экран ----
    if (delPressed) { backspace(); dirty = true; }
    if (s.fn) {
      if (leftPressed && st.cursor > 0) st.cursor--;
      if (rightPressed && st.cursor < (int)st.input.length()) st.cursor++;
      if (upPressed) recall(-1);
      if (downPressed) recall(+1);
    } else {
      for (const auto& pos : keyList) {
        uint16_t code = keyPositionCode(pos);
        if (!containsCode(newKeys, code)) continue;
        char c = (char)kb.getKey(pos);
        if (isBackspaceChar(c)) continue;
        if (isDelPhysical(pos, c)) continue;
        if (s.enter) continue;
        if (c < 32 || c > 126) continue;
        if (s.ctrl) handleCtrl(c);
        else insertChar(c);
        dirty = true;
      }
      if (enterPressed) submit();
      if (tabPressed) st.deg = !st.deg;
      if (optPressed) st.frac = !st.frac;
    }
  }

  static uint32_t blink = 0;
  uint32_t phase = millis() / 500;
  if (phase != blink) { blink = phase; dirty = true; }

  if (dirty) {
    auto state = kb.keysState();
    ui::draw(st, state.shift, state.fn);
  }
  delay(5);
}