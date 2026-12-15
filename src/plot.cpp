#include "plot.h"
#include "calc.h"
#include <cmath>
#include <cstdio>

namespace plot {

bool parseRange(const String& s, Range& out) {
  out = Range();
  String t = s;
  t.trim();
  if (t.length() == 0) return false;

  int xpos = -1;
  for (int i = 0; i < (int)t.length(); i++) {
    if (t[i] == 'x' || t[i] == 'X') { xpos = i; break; }
  }
  if (xpos < 0) return false;

  String left = t.substring(0, xpos);
  left.trim();
  if (left.length() > 0) {
    char op1 = 0, op2 = 0;
    if (left.endsWith("<=")) { op1 = '<'; op2 = '='; left = left.substring(0, left.length()-2); }
    else if (left.endsWith(">=")) { op1 = '>'; op2 = '='; left = left.substring(0, left.length()-2); }
    else if (left.endsWith("<")) { op1 = '<'; left = left.substring(0, left.length()-1); }
    else if (left.endsWith(">")) { op1 = '>'; left = left.substring(0, left.length()-1); }
    else return false;
    left.trim();
    if (left.length() == 0) return false;
    double val = left.toDouble();
    if (op1 == '<') { out.hasLow = true; out.low = val; out.lowIncl = (op2 == '='); }
    else { out.hasHigh = true; out.high = val; out.highIncl = (op2 == '='); }
  }

  String right = t.substring(xpos + 1);
  right.trim();
  if (right.length() > 0) {
    char op1 = 0, op2 = 0;
    if (right.startsWith("<=")) { op1 = '<'; op2 = '='; right = right.substring(2); }
    else if (right.startsWith(">=")) { op1 = '>'; op2 = '='; right = right.substring(2); }
    else if (right.startsWith("<")) { op1 = '<'; right = right.substring(1); }
    else if (right.startsWith(">")) { op1 = '>'; right = right.substring(1); }
    else return false;
    right.trim();
    if (right.length() == 0) return false;
    double val = right.toDouble();
    if (op1 == '<') { out.hasHigh = true; out.high = val; out.highIncl = (op2 == '='); }
    else { out.hasLow = true; out.low = val; out.lowIncl = (op2 == '='); }
  }

  return out.hasLow || out.hasHigh;
}

bool inRange(const Range& r, double x) {
  if (r.hasLow) {
    if (r.lowIncl ? (x < r.low) : (x <= r.low)) return false;
  }
  if (r.hasHigh) {
    if (r.highIncl ? (x > r.high) : (x >= r.high)) return false;
  }
  return true;
}

static const uint16_t kColors[] = {
  0x07FF,
  0xFFE0,
  0xF81F,
  0x07E0,
  0xFD20,
};

uint16_t curveColor(int idx) {
  return kColors[idx % 5];
}

double evalCurve(const PlotCurve& c, double x, bool deg, bool* ok) {
  std::string expr = std::string(c.expr.c_str());
  double v = calc::evalAtX(expr, x, deg);
  if (!std::isfinite(v)) { if (ok) *ok = false; return 0; }
  if (ok) *ok = true;
  return v;
}

String fmtNum(double v) {
  if (!std::isfinite(v)) return "—";
  char buf[24];
  if (std::fabs(v - std::round(v)) < 1e-9 && std::fabs(v) < 1e12) {
    snprintf(buf, sizeof(buf), "%.0f", v);
  } else {
    snprintf(buf, sizeof(buf), "%.4g", v);
  }
  return String(buf);
}

std::vector<String> analyzeCurve(const PlotCurve& c, bool deg, double xmin, double xmax) {
  (void)xmin; (void)xmax;

  std::vector<String> out;
  if (c.expr.length() == 0) { out.push_back("Пустая формула"); return out; }

  out.push_back("~Статистика");
  out.push_back("f(x) = " + c.expr);
  if (c.rangeStr.length() > 0) out.push_back("Огр.: " + c.rangeStr);

  // ---- 1) Уходит ли f на ±∞ при x → ±∞ ----
  bool hiDef = false, loDef = false;
  {
    bool oH, oL;
    double vH = evalCurve(c, 1e12, deg, &oH);
    double vL = evalCurve(c, -1e12, deg, &oL);
    hiDef = oH && std::isfinite(vH);
    loDef = oL && std::isfinite(vL);
  }

  bool yPosInf = false, yNegInf = false;
  {
    const double pts[] = {-1e12, -1e10, -1e8, -1e6, -1e4, -1.0, -1e-3, -1e-6,
                           1e-6,   1e-3,   1.0, 1e4,  1e6, 1e8, 1e10, 1e12};
    for (double x : pts) {
      bool o;
      double y = evalCurve(c, x, deg, &o);
      if (o && std::isfinite(y)) {
        if (y > 1e4) yPosInf = true;
        if (y < -1e4) yNegInf = true;
      }
    }
  }

  // ---- 2) Границы домена и значений ----
  double loBound = INFINITY, hiBound = -INFINITY;
  double yLo = INFINITY, yHi = -INFINITY;
  const int NS = 4000;
  for (int i = 0; i < NS; i++) {
    double x = -100.0 + 200.0 * i / (NS - 1);
    bool o;
    double y = evalCurve(c, x, deg, &o);
    if (o && std::isfinite(y)) {
      if (x < loBound) loBound = x;
      if (x > hiBound) hiBound = x;
      if (y < yLo) yLo = y;
      if (y > yHi) yHi = y;
    }
  }

  // ---- 3) Область определения ----
  String dom = "Обл. опр.: ";
  dom += loDef ? "(-∞" : "[" + fmtNum(loBound);
  dom += ", ";
  dom += hiDef ? "+∞)" : fmtNum(hiBound) + "]";
  out.push_back(dom);

  // ---- 4) Область значений ----
  if (!std::isfinite(yLo)) {
    out.push_back("Обл. знач.: пусто");
    return out;
  }
  String rng = "Обл. знач.: ";
  rng += yNegInf ? "(-∞" : "[" + fmtNum(yLo);
  rng += ", ";
  rng += yPosInf ? "+∞)" : fmtNum(yHi) + "]";
  out.push_back(rng);

  // ---- 5) Сетка для нулей/монотонности/экстремумов ----
  const int N = 400;
  std::vector<double> xs(N), ys(N);
  std::vector<bool> valid(N);
  for (int i = 0; i < N; i++) {
    xs[i] = -100.0 + 200.0 * i / (N - 1);
    bool o;
    ys[i] = evalCurve(c, xs[i], deg, &o);
    valid[i] = o && std::isfinite(ys[i]);
  }

  // Нули
  {
    String z;
    for (int i = 1; i < N; i++) {
      if (!valid[i-1] || !valid[i]) continue;
      if (ys[i-1] == 0) { if (z.length()) z += ", "; z += fmtNum(xs[i-1]); continue; }
      if (ys[i-1] * ys[i] < 0) {
        double t = ys[i-1] / (ys[i-1] - ys[i]);
        double zx = xs[i-1] + t * (xs[i] - xs[i-1]);
        if (z.length()) z += ", ";
        z += fmtNum(zx);
      }
    }
    out.push_back(z.length() ? "Нули: " + z : "Нули: нет");
  }

  // Монотонность
  {
    String inc, dec;
    int start = -1, dir = 0;
    char buf[96];
    for (int i = 1; i < N; i++) {
      if (!valid[i-1] || !valid[i]) { dir = 0; start = -1; continue; }
      double dy = ys[i] - ys[i-1];
      int nd = (dy > 1e-9) ? 1 : (dy < -1e-9 ? -1 : 0);
      if (nd == 0) continue;
      if (nd != dir) {
        if (dir != 0 && start >= 0) {
          snprintf(buf, sizeof(buf), "[%.3g,%.3g] ", xs[start], xs[i-1]);
          (dir == 1 ? inc : dec) += buf;
        }
        dir = nd; start = i - 1;
      }
    }
    if (dir != 0 && start >= 0) {
      snprintf(buf, sizeof(buf), "[%.3g,%.3g] ", xs[start], xs[N-1]);
      (dir == 1 ? inc : dec) += buf;
    }
    out.push_back(inc.length() ? "Возр.: " + inc : "Возр.: нет");
    out.push_back(dec.length() ? "Убыв.: " + dec : "Убыв.: нет");
  }

  // Экстремумы
  {
    if (yPosInf && yNegInf) {
      out.push_back("Макс: +∞, Мин: -∞");
    } else if (yPosInf) {
      int minI = -1;
      for (int i = 0; i < N; i++)
        if (valid[i] && (minI < 0 || ys[i] < ys[minI])) minI = i;
      if (minI >= 0) {
        char buf[80];
        snprintf(buf, sizeof(buf), "Мин: %.4g при x=%.4g", ys[minI], xs[minI]);
        out.push_back(buf);
      }
      out.push_back("Макс: +∞");
    } else if (yNegInf) {
      int maxI = -1;
      for (int i = 0; i < N; i++)
        if (valid[i] && (maxI < 0 || ys[i] > ys[maxI])) maxI = i;
      if (maxI >= 0) {
        char buf[80];
        snprintf(buf, sizeof(buf), "Макс: %.4g при x=%.4g", ys[maxI], xs[maxI]);
        out.push_back(buf);
      }
      out.push_back("Мин: -∞");
    } else {
      int maxI = -1, minI = -1;
      for (int i = 0; i < N; i++) {
        if (!valid[i]) continue;
        if (maxI < 0 || ys[i] > ys[maxI]) maxI = i;
        if (minI < 0 || ys[i] < ys[minI]) minI = i;
      }
      char buf[80];
      if (maxI >= 0) {
        snprintf(buf, sizeof(buf), "Макс: %.4g при x=%.4g", ys[maxI], xs[maxI]);
        out.push_back(buf);
      }
      if (minI >= 0) {
        snprintf(buf, sizeof(buf), "Мин: %.4g при x=%.4g", ys[minI], xs[minI]);
        out.push_back(buf);
      }
    }
  }

  return out;
}

}  // namespace plot