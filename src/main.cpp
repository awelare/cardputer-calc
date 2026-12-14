#include <M5Cardputer.h>
#include "engine.h"
#include "state.h"
#include "ui.h"

#include <vector>
#include <stdint.h>
#include <ctype.h>

static State st;
static int recallIdx = 0;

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
  for (uint16_t v : list) {
    if (v == code) return true;
  }
  return false;
}

static void insertChar(char c) {
  st.input = st.input.substring(0, st.cursor) +
             String(c) +
             st.input.substring(st.cursor);
  st.cursor++;
}

static void insertStr(const char* t) {
  while (*t) insertChar(*t++);
}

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
    String line = nl < 0 ? text.substring(pos)
                         : text.substring(pos, nl);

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

  String r = evalExpr(st.input, st.deg, st.frac);

  if (r.length() > 0 && r[0] == '@') {
    openView(r.substring(1));
    r = "[таблица]";
  }

  st.history.push_back({st.input, r});

  if (st.history.size() > 20) {
    st.history.erase(st.history.begin());
  }

  st.input = "";
  st.cursor = 0;
  recallIdx = st.history.size();
}

static void recall(int dir) {
  int n = st.history.size();
  if (n == 0) return;

  recallIdx += dir;

  if (recallIdx < 0) recallIdx = 0;

  if (recallIdx >= n) {
    recallIdx = n;
    st.input = "";
  } else {
    st.input = st.history[recallIdx].expr;
  }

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
  }
}

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  ui::begin();
}

void loop() {
  M5Cardputer.update();

  auto& kb = M5Cardputer.Keyboard;
  auto s = kb.keysState();

  bool dirty = false;

  std::vector<uint16_t> currentKeys;
  std::vector<uint16_t> newKeys;

  const auto& keyList = kb.keyList();

  for (const auto& pos : keyList) {
    uint16_t code = keyPositionCode(pos);
    currentKeys.push_back(code);

    if (!containsCode(previousKeys, code)) {
      newKeys.push_back(code);
    }
  }

  previousKeys = currentKeys;

  // ---- Специальные клавиши по фронту ----
  bool delPressed = s.del && !prevDel;
  bool enterPressed = s.enter && !prevEnter;
  bool tabPressed = s.tab && !prevTab;
  bool optPressed = s.opt && !prevOpt;

  prevDel = s.del;
  prevEnter = s.enter;
  prevTab = s.tab;
  prevOpt = s.opt;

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

  prevUp = upNow;
  prevDown = downNow;
  prevLeft = leftNow;
  prevRight = rightNow;

  // Кнопка G0: закрыть таблицу.
  if (M5Cardputer.BtnA.wasPressed() && st.view) {
    st.view = false;
    dirty = true;
  }

  if (!newKeys.empty() || delPressed || enterPressed ||
      tabPressed || optPressed || upPressed || downPressed ||
      leftPressed || rightPressed) {

    if (st.view) {
      if (upPressed) st.top--;
      if (downPressed) st.top++;
      if (leftPressed) st.top -= 5;
      if (rightPressed) st.top += 5;

      if (enterPressed || delPressed || tabPressed) {
        st.view = false;
      }

      int maxTop = (int)st.lines.size() - 6;
      if (maxTop < 0) maxTop = 0;

      if (st.top > maxTop) st.top = maxTop;
      if (st.top < 0) st.top = 0;
    } else {
      // ---- Del (Backspace) обрабатываем ДО fn-ветки, чтобы работало без Fn ----
      if (delPressed) {
        backspace();
        dirty = true;
      }

      if (s.fn) {
        // Fn + стрелки: ←/→ курсор, ↑/↓ история.
        if (leftPressed && st.cursor > 0) st.cursor--;
        if (rightPressed && st.cursor < (int)st.input.length()) st.cursor++;
        if (upPressed) recall(-1);
        if (downPressed) recall(+1);
      } else {
        for (const auto& pos : keyList) {
          uint16_t code = keyPositionCode(pos);

          if (!containsCode(newKeys, code)) continue;

          char c = (char)kb.getKey(pos);

          // Фоллбэк 1: физический Backspace приходит как 8 или 127.
          if (c == 8 || c == 127) {
            if (!delPressed) backspace();
            dirty = true;
            continue;
          }

          // Фоллбэк 2: клавиша Del в правом верхнем углу приходит как '*'.
          // Позиция: верхний ряд (y == 0), правый край (x >= 12).
          if (c == '*' && pos.y == 0 && pos.x >= 12) {
            if (!delPressed) backspace();
            dirty = true;
            continue;
          }

          // Не вставляем символы, пока зажат Enter (на некоторых раскладках
          // Enter возвращает печатный символ вроде '(' вместо '\n').
          if (s.enter) continue;

          if (c < 32 || c > 126) continue;

          if (s.ctrl) {
            handleCtrl(c);
          } else {
            insertChar(c);
          }
          dirty = true;
        }

        if (enterPressed) submit();
        if (tabPressed) st.deg = !st.deg;
        if (optPressed) st.frac = !st.frac;
      }
    }

    dirty = true;
  }

  static uint32_t blink = 0;
  uint32_t phase = millis() / 500;

  if (phase != blink) {
    blink = phase;
    dirty = true;
  }

  if (dirty) {
    auto state = kb.keysState();
    ui::draw(st, state.shift, state.fn);
  }

  delay(5);
}