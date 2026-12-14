#pragma once
#include <Arduino.h>
#include <vector>

struct Entry {
  String expr;
  String result;
};

struct State {
  std::vector<Entry> history;
  String input;
  int cursor = 0;
  bool deg = true;    // true = градусы, false = радианы
  bool frac = true;   // true = дроби, false = десятичные

  // экран таблицы (статистика и т.п.)
  bool view = false;
  String viewTitle;
  std::vector<String> lines;
  int top = 0;
};
