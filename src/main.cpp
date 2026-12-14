#include <M5Cardputer.h>
#include "engine.h"
#include "state.h"
#include "ui.h"

static State st;
static int recallIdx = 0;

static void insertChar(char c) {
  st.input = st.input.substring(0, st.cursor) + String(c) + st.input.substring(st.cursor);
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
  String r = evalExpr(st.input, st.deg, st.frac);
  if (r.length() > 0 && r[0] == '@') {  // результат-таблица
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
  if (recallIdx >= n) {
    recallIdx = n;
    st.input = "";
  } else {
    st.input = st.history[recallIdx].expr;
  }
  st.cursor = st.input.length();
}

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  ui::begin();
}

void loop() {
  M5Cardputer.update();
  auto& kb = M5Cardputer.Keyboard;
  bool dirty = false;

  // Кнопка G0 (сверху на корпусе): закрыть таблицу
  if (M5Cardputer.BtnA.wasPressed() && st.view) {
    st.view = false;
    dirty = true;
  }

  if (kb.isChange() && kb.isPressed()) {
    auto s = kb.keysState();
    if (st.view) {
      // Экран таблицы (без Fn): ; вверх, . вниз, , страница вверх, / страница вниз
      // Выход: Esc (клавиша `), Enter, Del, Tab или кнопка G0
      for (char c : s.word) {
        if (c == ';') st.top--;
        else if (c == '.') st.top++;
        else if (c == ',') st.top -= 5;
        else if (c == '/') st.top += 5;
        else if (c == '`' || c == 27) st.view = false;
      }
      if (s.enter || s.del || s.tab) st.view = false;
      int maxTop = (int)st.lines.size() - 6;
      if (maxTop < 0) maxTop = 0;
      if (st.top > maxTop) st.top = maxTop;
      if (st.top < 0) st.top = 0;
    } else {
      if (s.fn) {
        // Fn + ; . , /  = стрелки вверх, вниз, влево, вправо
        for (char c : s.word) {
          if (c == ',' && st.cursor > 0) st.cursor--;
          else if (c == '/' && st.cursor < (int)st.input.length()) st.cursor++;
          else if (c == ';') recall(-1);
          else if (c == '.') recall(+1);
        }
      } else if (s.ctrl) {
        // Ctrl + буква = быстрая вставка
        for (char c : s.word) {
          if (c == 'r' || c == 'R') insertStr("sqrt(");
          else if (c == 's' || c == 'S') insertStr("^2");
          else if (c == 'c' || c == 'C') insertStr("^3");
          else if (c == 'x' || c == 'X') insertStr("^(-1)");
          else if (c == 'p' || c == 'P') insertStr("pi");
        }
      } else {
        for (char c : s.word) insertChar(c);
      }
      if (s.del) backspace();
      if (s.enter) submit();
      if (s.tab) st.deg = !st.deg;    // Tab: DEG/RAD
      if (s.opt) st.frac = !st.frac;  // Opt: FRAC/DEC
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
    auto s = kb.keysState();
    ui::draw(st, s.shift, s.fn);
  }
  delay(5);
}