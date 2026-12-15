#pragma once
#include <Arduino.h>
#include <vector>
#include <stdint.h>

struct Entry {
  String expr;
  String result;
};

struct PlotCurve {
  String expr;
  String rangeStr;    // "3<x<=35", "x>0", "" — без ограничения
  uint16_t color;
};

struct State {
  std::vector<Entry> history;
  String input;
  int cursor = 0;
  bool deg = true;
  bool frac = true;

  // экран таблицы (статы, help)
  bool view = false;
  String viewTitle;
  std::vector<String> lines;
  int top = 0;
  int themeIdx = 0;

  // Графики
  bool plotForm = false;
  bool plotView = false;
  std::vector<PlotCurve> plotCurves;
  int plotEditIdx = -1;      // -1 = не редактируем; == curves.size() = добавляем новый
  bool plotEditRange = false; // редактируем поле range (а не expr)
  String plotEditBuf;
  int plotEditCursor = 0;
  // Камера графика
  double plotCx = 0;
  double plotCy = 0;
  double plotCells = 20;     // клеток по X (2..200)
};