#pragma once
#include <Arduino.h>
#include "state.h"

namespace plot {

    struct Range {
        bool hasLow = false;
        bool lowIncl = false;
        double low = 0;
        bool hasHigh = false;
        bool highIncl = false;
        double high = 0;
    };

    // Парсит строку диапазона вида "3<x<=35" или "x>0". Возвращает false если пусто/ошибка.
    bool parseRange(const String& s, Range& out);

    bool inRange(const Range& r, double x);

    uint16_t curveColor(int idx);

    double evalCurve(const PlotCurve& c, double x, bool deg, bool* ok);

    String fmtNum(double v);

    // Анализ функции для экрана статистики
    std::vector<String> analyzeCurve(const PlotCurve& c, bool deg, double xmin, double xmax);

}  // namespace plot