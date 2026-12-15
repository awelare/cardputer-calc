// Движок калькулятора: точные дроби, степени, корни, тригонометрия, логарифмы.
// Чистый C++ без Arduino и без исключений (компилируется и на ПК для тестов).
#include "calc.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <vector>

namespace calc {
namespace {

const double kPi = 3.14159265358979323846;
const char* g_err = nullptr;
std::string g_text;   // готовый текстовый ответ решателя уравнений
bool g_frac = true;

void fail(const char* m) {
  if (!g_err) g_err = m;
}

// ---------- число: точная дробь n/d или double ----------
// Значение: (n/d) * sqrt(m). При m == 1 это обычная дробь n/d.
struct Num {
  bool ex;     // true = точное значение
  int64_t n;
  int64_t d;   // d > 0
  double v;    // значение, если ex == false
  int64_t m;   // подкоренное число без квадратных множителей (1 = нет корня)
};

int64_t gcd64(int64_t a, int64_t b) {
  if (a < 0) a = -a;
  if (b < 0) b = -b;
  while (b) {
    int64_t t = a % b;
    a = b;
    b = t;
  }
  return a;
}

bool mulOv(int64_t a, int64_t b, int64_t& r) {
  if (a == 0 || b == 0) {
    r = 0;
    return false;
  }
  double ap = (double)a * (double)b;
  if (std::fabs(ap) > 9.0e18) return true;
  r = a * b;
  return false;
}

bool addOv(int64_t a, int64_t b, int64_t& r) {
  if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) return true;
  r = a + b;
  return false;
}

Num mkI(int64_t n) { return Num{true, n, 1, 0.0, 1}; }

Num mkF(int64_t n, int64_t d) {
  if (d == 0) {
    fail("Матем. ошибка");
    return mkI(0);
  }
  if (d < 0) {
    n = -n;
    d = -d;
  }
  int64_t g = gcd64(n, d);
  if (g > 1) {
    n /= g;
    d /= g;
  }
  return Num{true, n, d, 0.0, 1};
}

Num mkD(double v) {
  if (!std::isfinite(v)) {
    fail("Матем. ошибка");
    return mkI(0);
  }
  if (v == std::floor(v) && std::fabs(v) < 9.0e15) return mkI((int64_t)v);
  return Num{false, 0, 1, v, 1};
}

double dbl(const Num& a) {
  if (!a.ex) return a.v;
  double r = (double)a.n / (double)a.d;
  return a.m > 1 ? r * std::sqrt((double)a.m) : r;
}
bool isZero(const Num& a) { return a.ex ? a.n == 0 : a.v == 0.0; }
bool isR(const Num& a) { return a.ex && a.m == 1; }            // обычная дробь
bool isInt(const Num& a) { return a.ex && a.m == 1 && a.d == 1; }

Num neg(const Num& a) {
  Num r = a;
  if (r.ex) r.n = -r.n;
  else r.v = -r.v;
  return r;
}

// (n/d) * sqrt(m) с вынесением квадратов из-под корня: sqrt(8) -> 2*sqrt(2)
Num mkS(int64_t n, int64_t d, int64_t m) {
  if (m <= 0 || d == 0) {
    fail("Матем. ошибка");
    return mkI(0);
  }
  double approx = ((double)n / (double)d) * std::sqrt((double)m);
  if (n == 0) return mkI(0);
  if (m > 10000000000LL) return mkD(approx);
  int64_t k = 1;
  for (int64_t i = 2; i * i <= m; i++) {
    while (m % (i * i) == 0) {
      m /= i * i;
      k *= i;
    }
  }
  if (mulOv(n, k, n)) return mkD(approx);
  Num r = mkF(n, d);
  if (m > 1) r.m = m;
  return r;
}

Num add(const Num& a, const Num& b) {
  if (a.ex && b.ex && a.m == b.m) {
    int64_t g = gcd64(a.d, b.d);
    int64_t da = a.d / g, db = b.d / g;
    int64_t t1, t2, num, den;
    if (!mulOv(a.n, db, t1) && !mulOv(b.n, da, t2) && !addOv(t1, t2, num) && !mulOv(a.d, db, den)) {
      Num r = mkF(num, den);
      if (r.n != 0) r.m = a.m;
      return r;
    }
  }
  return mkD(dbl(a) + dbl(b));
}

Num sub(const Num& a, const Num& b) { return add(a, neg(b)); }

Num mul(const Num& a, const Num& b) {
  if (a.ex && b.ex) {
    int64_t g1 = gcd64(a.n, b.d);
    int64_t g2 = gcd64(b.n, a.d);
    int64_t n, d;
    if (!mulOv(a.n / g1, b.n / g2, n) && !mulOv(a.d / g2, b.d / g1, d)) {
      if (a.m == 1 && b.m == 1) return mkF(n, d);
      int64_t g = gcd64(a.m, b.m);
      int64_t mm;
      if (!mulOv(a.m / g, b.m / g, mm) && !mulOv(n, g, n)) return mkS(n, d, mm);
    }
  }
  return mkD(dbl(a) * dbl(b));
}

Num recip(const Num& a) {
  if (isZero(a)) {
    fail("Матем. ошибка");
    return mkI(0);
  }
  if (a.ex && a.m == 1) return mkF(a.d, a.n);
  if (a.ex) {
    int64_t t;
    if (!mulOv(a.n, a.m, t)) return mkS(a.d, t, a.m);  // 1/(r*sqrt(m)) = sqrt(m)/(r*m)
  }
  return mkD(1.0 / dbl(a));
}

Num divn(const Num& a, const Num& b) {
  if (isZero(b)) {
    fail("Матем. ошибка");
    return mkI(0);
  }
  return mul(a, recip(b));
}

// ---------- степени и корни ----------
Num powInt(const Num& b, int64_t e) {
  if (e == 0) return mkI(1);
  if (e < 0) {
    if (isZero(b)) {
      fail("Матем. ошибка");
      return mkI(0);
    }
    return powInt(recip(b), -e);
  }
  if (!b.ex || e > 200) return mkD(std::pow(dbl(b), (double)e));
  Num r = mkI(1), x = b;
  int64_t k = e;
  while (k > 0) {
    if (k & 1) {
      r = mul(r, x);
      if (!r.ex) return mkD(std::pow(dbl(b), (double)e));
    }
    k >>= 1;
    if (k) {
      x = mul(x, x);
      if (!x.ex) return mkD(std::pow(dbl(b), (double)e));
    }
  }
  return r;
}

// точный целый корень q-й степени из x >= 0
bool iroot(int64_t x, int q, int64_t& out) {
  if (x < 0) return false;
  if (x < 2) {
    out = x;
    return true;
  }
  int64_t c = (int64_t)std::llround(std::pow((double)x, 1.0 / q));
  for (int64_t t = c - 1; t <= c + 1; t++) {
    if (t < 0) continue;
    int64_t acc = 1;
    bool ov = false;
    for (int i = 0; i < q; i++) {
      if (mulOv(acc, t, acc)) {
        ov = true;
        break;
      }
    }
    if (!ov && acc == x) {
      out = t;
      return true;
    }
  }
  return false;
}

Num powN(const Num& a, const Num& b) {
  if (isInt(b)) {
    if (b.n > 1000000 || b.n < -1000000) return mkD(std::pow(dbl(a), (double)b.n));
    return powInt(a, b.n);
  }
  if (isR(a) && isR(b) && b.d <= 1000) {
    int q = (int)b.d;
    int64_t p = b.n;
    bool negBase = a.n < 0;
    if (negBase && q % 2 == 0) {
      fail("Матем. ошибка");
      return mkI(0);
    }
    int64_t rn, rd;
    if (iroot(negBase ? -a.n : a.n, q, rn) && iroot(a.d, q, rd)) {
      Num root = mkF(rn, rd);
      if (negBase) root = neg(root);
      return powInt(root, p);
    }
    int64_t mm;
    if (q == 2 && !negBase && !mulOv(a.n, a.d, mm)) return powInt(mkS(1, a.d, mm), p);  // sqrt(8) = 2sqrt(2)
    double base = dbl(a);
    double res = std::pow(std::fabs(base), (double)p / (double)q);
    if (negBase && (p % 2 != 0)) res = -res;
    return mkD(res);
  }
  double x = dbl(a), y = dbl(b);
  if (x < 0 || (x == 0 && y < 0)) {
    fail("Матем. ошибка");
    return mkI(0);
  }
  if (x == 0) return mkI(0);
  return mkD(std::pow(x, y));
}

// ---------- привязка к "красивым" значениям ----------
Num snapHalf(double r) {
  const double eps = 1e-14;
  if (std::fabs(r) < eps) return mkI(0);
  if (std::fabs(r - 1) < eps) return mkI(1);
  if (std::fabs(r + 1) < eps) return mkI(-1);
  if (std::fabs(r - 0.5) < eps) return mkF(1, 2);
  if (std::fabs(r + 0.5) < eps) return mkF(-1, 2);
  const double s2 = 0.70710678118654752, s3 = 0.86602540378443865;
  if (std::fabs(r - s2) < eps) return mkS(1, 2, 2);
  if (std::fabs(r + s2) < eps) return mkS(-1, 2, 2);
  if (std::fabs(r - s3) < eps) return mkS(1, 2, 3);
  if (std::fabs(r + s3) < eps) return mkS(-1, 2, 3);
  return mkD(r);
}

Num snapInt(double r, double eps) {
  double q = std::round(r);
  if (std::fabs(q) < 9.0e15 && std::fabs(r - q) < eps * std::fmax(1.0, std::fabs(r))) return mkI((int64_t)q);
  return mkD(r);
}

// ---------- тригонометрия ----------
double toRad(double x, bool deg) { return deg ? x * kPi / 180.0 : x; }

Num fnSin(const Num& a, bool deg) {
  double x = dbl(a);
  if (deg) x = std::fmod(x, 360.0);
  return snapHalf(std::sin(toRad(x, deg)));
}

Num fnCos(const Num& a, bool deg) {
  double x = dbl(a);
  if (deg) x = std::fmod(x, 360.0);
  return snapHalf(std::cos(toRad(x, deg)));
}

Num fnTan(const Num& a, bool deg) {
  double x = dbl(a);
  if (deg) {
    x = std::fmod(x, 180.0);
    if (x < 0) x += 180.0;
    if (std::fabs(x - 90.0) < 1e-9) {
      fail("Матем. ошибка");
      return mkI(0);
    }
  }
  double r = toRad(x, deg);
  if (!deg && std::fabs(std::cos(r)) < 1e-14) {
    fail("Матем. ошибка");
    return mkI(0);
  }
  double t = std::tan(r);
  if (std::fabs(t) < 1e-14) return mkI(0);
  if (std::fabs(t - 1) < 1e-14) return mkI(1);
  if (std::fabs(t + 1) < 1e-14) return mkI(-1);
  const double t3 = 1.7320508075688772, t33 = 0.57735026918962576;
  if (std::fabs(t - t3) < 1e-14) return mkS(1, 1, 3);
  if (std::fabs(t + t3) < 1e-14) return mkS(-1, 1, 3);
  if (std::fabs(t - t33) < 1e-14) return mkS(1, 3, 3);
  if (std::fabs(t + t33) < 1e-14) return mkS(-1, 3, 3);
  return mkD(t);
}

Num angleOut(double r, bool deg) {
  if (deg) r = r * 180.0 / kPi;
  return snapInt(r, 1e-9);
}

// ---------- прочие функции ----------
Num fnFloor(const Num& a) {
  if (isR(a)) {
    int64_t q = a.n / a.d;
    if (a.n % a.d < 0) q--;
    return mkI(q);
  }
  return mkD(std::floor(a.v));
}

Num fnFact(const Num& a) {
  if (!isInt(a) || a.n < 0 || a.n > 170) {
    fail("Матем. ошибка");
    return mkI(0);
  }
  if (a.n <= 20) {
    int64_t r = 1;
    for (int64_t i = 2; i <= a.n; i++) r *= i;
    return mkI(r);
  }
  double r = 1;
  for (int64_t i = 2; i <= a.n; i++) r *= (double)i;
  return mkD(r);
}

Num ctx_vars[26];
bool ctx_init = false;
Num ctx_ans;

void initCtx() {
  if (ctx_init) return;
  for (int i = 0; i < 26; i++) ctx_vars[i] = mkI(0);
  ctx_ans = mkI(0);
  ctx_init = true;
}

std::string i64s(int64_t v);
std::string solveQuad(const Num& a, const Num& b, const Num& c);
std::string solveSys2(const std::vector<Num>& a);
std::string solveSys3(const std::vector<Num>& a);
std::string solveStat(const std::vector<Num>& a);

// ---------- разбор выражений ----------
bool isDigC(char c) { return c >= '0' && c <= '9'; }
bool isAlphaC(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

Num parseNumberAt(const std::string& s, size_t& p) {
  size_t st = p;
  int digits = 0, fracDigits = 0;
  bool seenDot = false;
  int64_t mant = 0;
  while (p < s.size()) {
    char c = s[p];
    if (isDigC(c)) {
      if (digits < 18) mant = mant * 10 + (c - '0');
      digits++;
      if (seenDot) fracDigits++;
      p++;
    } else if (c == '.' && !seenDot) {
      seenDot = true;
      p++;
    } else {
      break;
    }
  }
  if (digits == 0) {
    fail("Синтаксис");
    return mkI(0);
  }
  if (digits <= 18) {
    int64_t den = 1;
    for (int i = 0; i < fracDigits; i++) den *= 10;
    return mkF(mant, den);
  }
  std::string t = s.substr(st, p - st);
  return mkD(std::strtod(t.c_str(), nullptr));
}
  // Предобъявление: реализация ниже, в конце anonymous namespace
  Num fnConv(int64_t from, int64_t to, const std::string& x);
  struct Parser {
    const std::string& s;
    size_t p;
    bool deg;
    bool plotMode = false;
    Num plotX = mkI(0);

    Parser(const std::string& str, bool d) : s(str), p(0), deg(d) {}

  char peek() const { return p < s.size() ? s[p] : '\0'; }
  void ws() {
    while (p < s.size() && s[p] == ' ') p++;
  }
  static bool isDig(char c) { return c >= '0' && c <= '9'; }
  static bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

  Num parseAll() {
    Num v = expr();
    ws();
    if (!g_err && p < s.size()) fail("Синтаксис");
    return v;
  }

  Num expr() {
    Num v = term();
    while (!g_err) {
      ws();
      char c = peek();
      if (c == '+') {
        p++;
        v = add(v, term());
      } else if (c == '-') {
        p++;
        v = sub(v, term());
      } else {
        break;
      }
    }
    return v;
  }

  Num term() {
    Num v = unary();
    while (!g_err) {
      ws();
      char c = peek();
      if (c == '*') {
        p++;
        v = mul(v, unary());
      } else if (c == '/') {
        p++;
        v = divn(v, unary());
      } else if (isDig(c) || c == '.' || c == '(' || isAlpha(c)) {
        v = mul(v, power());  // неявное умножение: 2pi, 3(4+1)
      } else {
        break;
      }
    }
    return v;
  }

  Num unary() {
    ws();
    char c = peek();
    if (c == '-') {
      p++;
      return neg(unary());
    }
    if (c == '+') {
      p++;
      return unary();
    }
    return power();
  }

  Num power() {
    Num b = postfix();
    ws();
    if (!g_err && peek() == '^') {
      p++;
      Num e = unary();
      return powN(b, e);
    }
    return b;
  }

  Num postfix() {
    Num v = primary();
    while (!g_err) {
      ws();
      if (peek() == '!') {
        p++;
        v = fnFact(v);
      } else {
        break;
      }
    }
    return v;
  }

  Num number() { return parseNumberAt(s, p); }

  Num primary() {
    ws();
    char c = peek();
    if (isDig(c) || c == '.') return number();
    if (c == '(') {
      p++;
      Num v = expr();
      ws();
      if (peek() == ')') p++;
      else if (p < s.size()) fail("Синтаксис");  // конец строки = автозакрытие
      return v;
    }
    if (isAlpha(c)) {
      size_t st = p;
      while (isAlpha(peek())) p++;
      std::string id = s.substr(st, p - st);
      if ((id == "log" || id == "sys") && isDig(peek())) {  // log2, sys2, sys3
        p++;
        id = s.substr(st, p - st);
      }
      return identifier(id);
    }
    fail("Синтаксис");
    return mkI(0);
  }
  // conv(from, to, x) — аргументы читаются как строки (в x бывают буквы A-Z)
  Num parseConvArgs() {
    p++;  // пропустить '('
    std::vector<std::string> args;
    std::string cur;
    int depth = 0;
    while (p < s.size()) {
      char c = s[p];
      if (c == '(') { depth++; cur += c; p++; }
      else if (c == ')') {
        if (depth == 0) { args.push_back(cur); p++; break; }
        depth--; cur += c; p++;
      } else if (c == ',' && depth == 0) {
        args.push_back(cur); cur.clear(); p++;
      } else {
        cur += c; p++;
      }
    }
    for (auto& a : args) {
      std::string t;
      for (char c : a) if (c != ' ') t += c;
      a = t;
    }
    if (args.size() != 3) { fail("conv: 3 аргумента"); return mkI(0); }
    int64_t from = atoll(args[0].c_str());
    int64_t to   = atoll(args[1].c_str());
    return fnConv(from, to, args[2]);
  }

    Num identifier(const std::string& id) {
      if (plotMode && id == "x") return plotX;
      if (id == "conv") { ws(); if (peek() == '(') return parseConvArgs(); }
      ws();
      if (peek() == '(') {
      p++;
      std::vector<Num> args;
      args.push_back(expr());
      ws();
      while (!g_err && peek() == ',') {
        p++;
        args.push_back(expr());
        ws();
      }
      if (peek() == ')') p++;
      else if (p < s.size()) fail("Синтаксис");
      if (g_err) return mkI(0);
      return func(id, args);
    }
    if (id.size() == 1 && id[0] >= 'A' && id[0] <= 'Z') return ctx_vars[id[0] - 'A'];
    if (id == "pi") return mkD(kPi);
    if (id == "e") return mkD(std::exp(1.0));
    if (id == "ans") return ctx_ans;
    fail("Синтаксис");
    return mkI(0);
  }

  bool need(const std::vector<Num>& a, size_t k) {
    if (a.size() != k) {
      fail("Синтаксис");
      return false;
    }
    return true;
  }

  Num func(const std::string& f, std::vector<Num>& a) {
    if (f == "gcd" || f == "lcm" || f == "nod" || f == "nok") {  // НОД / НОК от 2 и более чисел
      if (a.size() < 2) {
        fail("Синтаксис");
        return mkI(0);
      }
      bool isG = (f == "gcd" || f == "nod");
      for (const Num& x : a)
        if (!isInt(x)) {
          fail("Матем. ошибка");
          return mkI(0);
        }
      int64_t acc = a[0].n < 0 ? -a[0].n : a[0].n;
      double dacc = (double)acc;
      bool big = false;
      for (size_t i = 1; i < a.size(); i++) {
        int64_t x = a[i].n < 0 ? -a[i].n : a[i].n;
        int64_t g = gcd64(acc, x);
        if (isG) {
          acc = g;
        } else if (g == 0) {
          acc = 0;
        } else {
          dacc = dacc / (double)g * (double)x;
          int64_t t;
          if (!big && !mulOv(acc / g, x, t)) acc = t;
          else big = true;
        }
      }
      return (!isG && big) ? mkD(dacc) : mkI(acc);
    }
    if (f == "fac") {  // разложение на простые множители
      if (!need(a, 1)) return mkI(0);
      if (!isInt(a[0]) || a[0].n < 1 || a[0].n > 10000000000LL) {
        fail("Матем. ошибка");
        return mkI(0);
      }
      int64_t n = a[0].n;
      if (n == 1) {
        g_text = "1";
        return mkI(0);
      }
      std::string out;
      int cnt = 0;
      for (int64_t q = 2; q * q <= n; q++) {
        int e = 0;
        while (n % q == 0) {
          n /= q;
          e++;
        }
        if (e) {
          cnt++;
          if (!out.empty()) out += "*";
          out += i64s(q);
          if (e > 1) out += "^" + i64s(e);
        }
      }
      if (n > 1) {
        cnt++;
        if (!out.empty()) out += "*";
        out += i64s(n);
      }
      if (cnt == 1 && out.find('^') == std::string::npos && out.find('*') == std::string::npos) out += " (простое)";
      g_text = out;
      return mkI(0);
    }
    if (f == "stat") {
      g_text = solveStat(a);
      return mkI(0);
    }
    if (f == "quad") {
      if (need(a, 3)) g_text = solveQuad(a[0], a[1], a[2]);
      return mkI(0);
    }
    if (f == "sys2") {
      if (need(a, 6)) g_text = solveSys2(a);
      return mkI(0);
    }
    if (f == "sys3") {
      if (need(a, 12)) g_text = solveSys3(a);
      return mkI(0);
    }
    // функции с одним аргументом
    static const char* one[] = {"sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh",
                                "sqrt", "r", "sqr", "cbrt", "abs", "exp", "ln", "log", "log2", "floor",
                                "ceil", "round", "sgn", "rad", "deg"};
    bool isOne = false;
    for (const char* n : one)
      if (f == n) isOne = true;
    if (isOne) {
      if (!need(a, 1)) return mkI(0);
      const Num& x = a[0];
      double xv = dbl(x);
      if (f == "sin") return fnSin(x, deg);
      if (f == "cos") return fnCos(x, deg);
      if (f == "tan") return fnTan(x, deg);
      if (f == "asin" || f == "acos") {
        if (std::fabs(xv) > 1.0 + 1e-12) {
          fail("Матем. ошибка");
          return mkI(0);
        }
        if (xv > 1) xv = 1;
        if (xv < -1) xv = -1;
        return angleOut(f == "asin" ? std::asin(xv) : std::acos(xv), deg);
      }
      if (f == "atan") return angleOut(std::atan(xv), deg);
      if (f == "sinh") return mkD(std::sinh(xv));
      if (f == "cosh") return mkD(std::cosh(xv));
      if (f == "tanh") return mkD(std::tanh(xv));
      if (f == "sqrt" || f == "r") return powN(x, mkF(1, 2));
      if (f == "sqr") return powInt(x, 2);
      if (f == "cbrt") return powN(x, mkF(1, 3));
      if (f == "abs") return (dbl(x) < 0) ? neg(x) : x;
      if (f == "exp") return mkD(std::exp(xv));
      if (f == "ln" || f == "log" || f == "log2") {
        if (xv <= 0) {
          fail("Матем. ошибка");
          return mkI(0);
        }
        double r = (f == "ln") ? std::log(xv) : (f == "log") ? std::log10(xv) : std::log2(xv);
        return snapInt(r, 1e-13);
      }
      if (f == "floor") return fnFloor(x);
      if (f == "ceil") return neg(fnFloor(neg(x)));
      if (f == "round") {
        Num half = mkF(1, 2);
        return (xv < 0) ? neg(fnFloor(add(neg(x), half))) : fnFloor(add(x, half));
      }
      if (f == "sgn") return mkI(xv > 0 ? 1 : (xv < 0 ? -1 : 0));
      if (f == "rad") return mkD(xv * kPi / 180.0);
      if (f == "deg") return mkD(xv * 180.0 / kPi);
    }
    // функции с двумя аргументами
    if (f == "root" || f == "logb" || f == "mod" || f == "gcd" || f == "lcm" || f == "ncr" ||
        f == "npr" || f == "min" || f == "max") {
      if (!need(a, 2)) return mkI(0);
      const Num& x = a[0];
      const Num& y = a[1];
      if (f == "root") return powN(y, recip(x));
      if (f == "logb") {
        double b = dbl(x), v = dbl(y);
        if (b <= 0 || b == 1 || v <= 0) {
          fail("Матем. ошибка");
          return mkI(0);
        }
        return snapInt(std::log(v) / std::log(b), 1e-12);
      }
      if (f == "mod") {
        if (isZero(y)) {
          fail("Матем. ошибка");
          return mkI(0);
        }
        return sub(x, mul(y, fnFloor(divn(x, y))));
      }
      if (f == "min") return dbl(x) <= dbl(y) ? x : y;
      if (f == "max") return dbl(x) >= dbl(y) ? x : y;
      if (!isInt(x) || !isInt(y)) {
        fail("Матем. ошибка");
        return mkI(0);
      }
      if (f == "gcd") return mkI(gcd64(x.n, y.n));
      if (f == "lcm") {
        int64_t g = gcd64(x.n, y.n), r;
        if (g == 0) return mkI(0);
        if (mulOv(x.n / g, y.n, r)) return mkD((double)(x.n / g) * (double)y.n);
        return mkI(r < 0 ? -r : r);
      }
      // ncr / npr
      int64_t n = x.n, k = y.n;
      if (n < 0 || k < 0 || k > n || k > 1000) {
        fail("Матем. ошибка");
        return mkI(0);
      }
      Num res = mkI(1);
      if (f == "ncr") {
        for (int64_t j = 1; j <= k; j++) res = divn(mul(res, mkI(n - k + j)), mkI(j));
      } else {
        for (int64_t i = 0; i < k; i++) res = mul(res, mkI(n - i));
      }
      return res;
    }
    fail("Синтаксис");
    return mkI(0);
  }
};

// ---------- вывод ----------
std::string fmtDouble(double v) {
  if (!std::isfinite(v)) return "Матем. ошибка";
  if (v == 0) return "0";
  char buf[48];
  if (std::fabs(v) < 1e15 && v == std::floor(v)) {
    snprintf(buf, sizeof(buf), "%.0f", v);
    return buf;
  }
  snprintf(buf, sizeof(buf), "%.10g", v);
  std::string s = buf;
  size_t e = s.find('e');
  if (e != std::string::npos) {
    int ex = atoi(s.c_str() + e + 1);
    char eb[16];
    snprintf(eb, sizeof(eb), "E%d", ex);
    return s.substr(0, e) + eb;
  }
  return s;
}

std::string fmtSurd(const Num& a) {
  char buf[64];
  int64_t an = a.n < 0 ? -a.n : a.n;
  std::string out = a.n < 0 ? "-" : "";
  if (an != 1) {
    snprintf(buf, sizeof(buf), "%lld", (long long)an);
    out += buf;
  }
  snprintf(buf, sizeof(buf), "sqrt(%lld)", (long long)a.m);
  out += buf;
  if (a.d != 1) {
    snprintf(buf, sizeof(buf), "/%lld", (long long)a.d);
    out += buf;
  }
  return out;
}

std::string fmt(const Num& a, bool frac) {
  char buf[48];
  if (a.ex && a.m > 1) return frac ? fmtSurd(a) : fmtDouble(dbl(a));
  if (a.ex) {
    if (a.d == 1) {
      snprintf(buf, sizeof(buf), "%lld", (long long)a.n);
      return buf;
    }
    if (frac) {
      snprintf(buf, sizeof(buf), "%lld/%lld", (long long)a.n, (long long)a.d);
      return buf;
    }
    return fmtDouble((double)a.n / (double)a.d);
  }
  return fmtDouble(a.v);
}



// ---------- решатель уравнений ----------
std::string i64s(int64_t v) {
  char b[32];
  snprintf(b, sizeof(b), "%lld", (long long)v);
  return b;
}

std::string cplxDec(double re, double im) {
  std::string r;
  if (re != 0) r = fmtDouble(re);
  r += (im < 0) ? "-" : (r.empty() ? "" : "+");
  r += fmtDouble(std::fabs(im)) + "i";
  return r;
}

std::string quadDecimal(double a, double b, double c) {
  double D = b * b - 4 * a * c;
  double u = -b / (2 * a);
  if (D == 0) return "x=" + fmtDouble(u);
  if (D > 0) {
    double w = std::sqrt(D) / (2 * a);
    if (w < 0) w = -w;
    return "x1=" + fmtDouble(u - w) + "; x2=" + fmtDouble(u + w);
  }
  double w = std::sqrt(-D) / (2 * std::fabs(a));
  return "x1=" + cplxDec(u, -w) + "; x2=" + cplxDec(u, w);
}

std::string solveQuad(const Num& a, const Num& b, const Num& c) {
  if (isZero(a)) {
    if (isZero(b)) return isZero(c) ? "Любое x" : "Нет решений";
    return "x=" + fmt(divn(neg(c), b), g_frac);
  }
  if (!isR(a) || !isR(b) || !isR(c)) return quadDecimal(dbl(a), dbl(b), dbl(c));
  Num D = sub(mul(b, b), mul(mkI(4), mul(a, c)));
  Num twoA = mul(mkI(2), a);
  Num u = divn(neg(b), twoA);
  if (g_err) return "";
  if (!isR(D) || !isR(u)) return quadDecimal(dbl(a), dbl(b), dbl(c));
  if (isZero(D)) return "x=" + fmt(u, g_frac);
  bool imag = dbl(D) < 0;
  Num s = powN(imag ? neg(D) : D, mkF(1, 2));  // r*sqrt(m)
  if (g_err) return "";
  if (!imag && isR(s)) {
    Num w = divn(s, twoA);
    Num r1 = sub(u, w), r2 = add(u, w);
    if (dbl(r1) > dbl(r2)) {
      Num t = r1;
      r1 = r2;
      r2 = t;
    }
    return "x1=" + fmt(r1, g_frac) + "; x2=" + fmt(r2, g_frac);
  }
  if (!s.ex) return quadDecimal(dbl(a), dbl(b), dbl(c));
  Num w = divn(mkF(s.n, s.d), twoA);
  if (dbl(w) < 0) w = neg(w);
  if (!g_frac) return quadDecimal(dbl(a), dbl(b), dbl(c));
  int64_t L = u.d / gcd64(u.d, w.d);
  int64_t nu, nw;
  if (mulOv(L, w.d, L) || mulOv(u.n, L / u.d, nu) || mulOv(w.n, L / w.d, nw))
    return quadDecimal(dbl(a), dbl(b), dbl(c));
  std::string rad = (nw == 1 ? "" : i64s(nw));
  if (s.m > 1) rad += "sqrt(" + i64s(s.m) + ")";
  if (imag) rad += "i";
  std::string out;
  for (int k = 0; k < 2; k++) {
    char sg = k == 0 ? '-' : '+';
    std::string numer, root;
    if (nu != 0) numer = i64s(nu) + sg + rad;
    else numer = (sg == '-' ? "-" : "") + rad;
    if (L == 1) root = numer;
    else if (nu != 0) root = "(" + numer + ")/" + i64s(L);
    else root = numer + "/" + i64s(L);
    out += (k == 0 ? "x1=" : "; x2=") + root;
  }
  return out;
}

Num det3(const Num& a, const Num& b, const Num& c, const Num& d, const Num& e, const Num& f,
         const Num& g, const Num& h, const Num& i) {
  Num t1 = mul(a, sub(mul(e, i), mul(f, h)));
  Num t2 = mul(b, sub(mul(d, i), mul(f, g)));
  Num t3 = mul(c, sub(mul(d, h), mul(e, g)));
  return add(sub(t1, t2), t3);
}

std::string solveSys2(const std::vector<Num>& v) {
  const Num &a1 = v[0], &b1 = v[1], &c1 = v[2], &a2 = v[3], &b2 = v[4], &c2 = v[5];
  Num det = sub(mul(a1, b2), mul(a2, b1));
  Num dx = sub(mul(c1, b2), mul(c2, b1));
  Num dy = sub(mul(a1, c2), mul(a2, c1));
  if (g_err) return "";
  if (isZero(det)) return (isZero(dx) && isZero(dy)) ? "Бесконечно много решений" : "Нет решений";
  return "x=" + fmt(divn(dx, det), g_frac) + "; y=" + fmt(divn(dy, det), g_frac);
}

std::string solveSys3(const std::vector<Num>& v) {
  // строки: a b c d (a*x + b*y + c*z = d)
  Num det = det3(v[0], v[1], v[2], v[4], v[5], v[6], v[8], v[9], v[10]);
  if (g_err) return "";
  if (isZero(det)) return "Нет единственного решения";
  Num dx = det3(v[3], v[1], v[2], v[7], v[5], v[6], v[11], v[9], v[10]);
  Num dy = det3(v[0], v[3], v[2], v[4], v[7], v[6], v[8], v[11], v[10]);
  Num dz = det3(v[0], v[1], v[3], v[4], v[5], v[7], v[8], v[9], v[11]);
  if (g_err) return "";
  return "x=" + fmt(divn(dx, det), g_frac) + "; y=" + fmt(divn(dy, det), g_frac) +
         "; z=" + fmt(divn(dz, det), g_frac);
}


// ---------- статистика ----------
std::string statVal(const Num& v) { return isR(v) ? fmt(v, g_frac) : fmtDouble(dbl(v)); }

bool numEq(const Num& a, const Num& b) {
  if (isR(a) && isR(b)) return a.n == b.n && a.d == b.d;
  double x = dbl(a), y = dbl(b);
  return std::fabs(x - y) < 1e-12 * std::fmax(1.0, std::fabs(x));
}

Num medianRange(const std::vector<Num>& v, size_t lo, size_t hi) {  // v отсортирован, диапазон [lo, hi)
  size_t n = hi - lo;
  if (n % 2) return v[lo + n / 2];
  return divn(add(v[lo + n / 2 - 1], v[lo + n / 2]), mkI(2));
}

std::string solveStat(const std::vector<Num>& in) {
  size_t n = in.size();
  if (n > 60) {
    fail("Максимум 60 чисел");
    return "";
  }
  Num N = mkI((int64_t)n);
  std::vector<Num> x = in;  // отсортированная копия
  for (size_t i = 1; i < n; i++) {
    Num key = x[i];
    size_t j = i;
    while (j > 0 && dbl(x[j - 1]) > dbl(key)) {
      x[j] = x[j - 1];
      j--;
    }
    x[j] = key;
  }
  Num sum = mkI(0), sumx2 = mkI(0);
  for (const Num& v : in) {
    sum = add(sum, v);
    sumx2 = add(sumx2, mul(v, v));
  }
  Num mean = divn(sum, N);
  std::vector<Num> dev(n), sq(n);
  Num sumsq = mkI(0), sumabs = mkI(0);
  for (size_t i = 0; i < n; i++) {
    dev[i] = sub(in[i], mean);
    sq[i] = mul(dev[i], dev[i]);
    sumsq = add(sumsq, sq[i]);
    sumabs = add(sumabs, dbl(dev[i]) < 0 ? neg(dev[i]) : dev[i]);
  }
  if (g_err) return "";
  Num varP = divn(sumsq, N);
  Num sdP = powN(varP, mkF(1, 2));

  std::vector<std::string> L;
  auto kv = [&](const char* k, const std::string& v) { L.push_back(std::string(k) + "=" + v); };
  L.push_back("@Статистика, n=" + i64s((int64_t)n));
  Num varS = n > 1 ? divn(sumsq, mkI((int64_t)n - 1)) : mkI(0);
  kv("Среднее", statVal(mean));
  kv("Минимум", statVal(x[0]));
  kv("Максимум", statVal(x[n - 1]));
  kv("Размах", statVal(sub(x[n - 1], x[0])));
  kv("Дисперсия (ген.)", statVal(varP));
  kv("Ст. откл. (ген.)", statVal(sdP));
  if (n > 1) {
    kv("Дисперсия (выб.)", statVal(varS));
    kv("Ст. откл. (выб.)", statVal(powN(varS, mkF(1, 2))));
  }
  kv("Сумма", statVal(sum));
  kv("Медиана", statVal(medianRange(x, 0, n)));
  // мода
  {
    size_t best = 1;
    for (size_t i = 0; i < n;) {
      size_t j = i;
      while (j < n && numEq(x[j], x[i])) j++;
      if (j - i > best) best = j - i;
      i = j;
    }
    std::string m;
    if (best > 1) {
      int shown = 0;
      for (size_t i = 0; i < n;) {
        size_t j = i;
        while (j < n && numEq(x[j], x[i])) j++;
        if (j - i == best && shown < 4) {
          if (!m.empty()) m += ", ";
          m += statVal(x[i]);
          shown++;
        }
        i = j;
      }
    } else {
      m = "нет";
    }
    kv("Мода", m);
  }
  L.push_back("~Прочее");
  kv("Сумма кв. откл.", statVal(sumsq));
  kv("Ср. абс. откл.", statVal(divn(sumabs, N)));
  kv("Сумма квадратов", statVal(sumx2));
  if (!isZero(mean)) {
    double cv = dbl(sdP) / std::fabs(dbl(mean)) * 100.0;
    kv("Коэфф. вариации", fmtDouble(cv) + "%");
  }
  if (n >= 2) {
    Num q1 = medianRange(x, 0, n / 2);
    Num q3 = medianRange(x, n - n / 2, n);
    kv("Q1", statVal(q1));
    kv("Q3", statVal(q3));
    kv("Межкв. размах", statVal(sub(q3, q1)));
  }
  L.push_back("~Отклонения");
  L.push_back("x\tx-ср\t(x-ср)^2");
  for (size_t i = 0; i < n; i++) L.push_back(statVal(in[i]) + "\t" + statVal(dev[i]) + "\t" + statVal(sq[i]));
  if (g_err) return "";
  std::string out;
  for (size_t i = 0; i < L.size(); i++) {
    if (i) out += "\n";
    out += L[i];
  }
  return out;
}

// ---------- упрощение выражений с x (многочлены) ----------
typedef std::vector<Num> Poly;  // c[i] — коэффициент при x^i
const size_t kMaxDeg = 24;

void ptrim(Poly& a) {
  while (!a.empty() && isZero(a.back())) a.pop_back();
}

bool okC(const Num& n) {
  if (!n.ex || n.m != 1) {
    fail("Слишком сложно");
    return false;
  }
  return true;
}

Poly pconst(const Num& v) {
  Poly r;
  if (!isZero(v)) r.push_back(v);
  return r;
}

Poly padd(const Poly& a, const Poly& b, bool subtract) {
  size_t n = a.size() > b.size() ? a.size() : b.size();
  Poly r(n, mkI(0));
  for (size_t i = 0; i < a.size(); i++) r[i] = a[i];
  for (size_t i = 0; i < b.size(); i++) {
    r[i] = subtract ? sub(r[i], b[i]) : add(r[i], b[i]);
    if (!okC(r[i])) return Poly();
  }
  ptrim(r);
  return r;
}

Poly pmul(const Poly& a, const Poly& b) {
  if (a.empty() || b.empty()) return Poly();
  size_t n = a.size() + b.size() - 1;
  if (n > kMaxDeg + 1) {
    fail("Слишком велико");
    return Poly();
  }
  Poly r(n, mkI(0));
  for (size_t i = 0; i < a.size(); i++)
    for (size_t j = 0; j < b.size(); j++) {
      r[i + j] = add(r[i + j], mul(a[i], b[j]));
      if (!okC(r[i + j])) return Poly();
    }
  ptrim(r);
  return r;
}

struct PolyParser {
  const std::string& s;
  size_t p;
  explicit PolyParser(const std::string& str) : s(str), p(0) {}

  char peek() const { return p < s.size() ? s[p] : '\0'; }
  void ws() {
    while (p < s.size() && s[p] == ' ') p++;
  }

  Poly parseAll() {
    Poly v = expr();
    ws();
    if (!g_err && p < s.size()) fail("Синтаксис");
    return v;
  }

  Poly expr() {
    Poly v = term();
    while (!g_err) {
      ws();
      char c = peek();
      if (c == '+') {
        p++;
        v = padd(v, term(), false);
      } else if (c == '-') {
        p++;
        v = padd(v, term(), true);
      } else {
        break;
      }
    }
    return v;
  }

  Poly term() {
    Poly v = unary();
    while (!g_err) {
      ws();
      char c = peek();
      if (c == '*') {
        p++;
        v = pmul(v, unary());
      } else if (c == '/') {
        p++;
        Poly d = unary();
        if (g_err) break;
        if (d.empty()) {
          fail("Матем. ошибка");
          return Poly();
        }
        if (d.size() != 1) {
          fail("Не многочлен");
          return Poly();
        }
        v = pmul(v, pconst(recip(d[0])));
      } else if (isDigC(c) || c == '.' || c == '(' || c == 'x') {
        v = pmul(v, power());
      } else {
        break;
      }
    }
    return v;
  }

  Poly unary() {
    ws();
    char c = peek();
    if (c == '-') {
      p++;
      return padd(Poly(), unary(), true);
    }
    if (c == '+') {
      p++;
      return unary();
    }
    return power();
  }

  Poly power() {
    Poly b = primary();
    ws();
    if (!g_err && peek() == '^') {
      p++;
      Poly e = unary();
      if (g_err) return Poly();
      Num ev = e.empty() ? mkI(0) : e[0];
      if (e.size() > 1 || !isInt(ev) || ev.n < 0 || ev.n > (int64_t)kMaxDeg) {
        fail("Не многочлен");
        return Poly();
      }
      Poly r = pconst(mkI(1));
      for (int64_t i = 0; i < ev.n && !g_err; i++) r = pmul(r, b);
      return r;
    }
    return b;
  }

  Poly primary() {
    ws();
    char c = peek();
    if (isDigC(c) || c == '.') return pconst(parseNumberAt(s, p));
    if (c == '(') {
      p++;
      Poly v = expr();
      ws();
      if (peek() == ')') p++;
      else if (p < s.size()) fail("Синтаксис");
      return v;
    }
    if (c == 'x') {
      p++;
      Poly r;
      r.push_back(mkI(0));
      r.push_back(mkI(1));
      return r;
    }
    fail("Синтаксис");
    return Poly();
  }
};

std::string fmtPoly(const Poly& poly, bool frac) {
  std::string out;
  char buf[64];
  for (int i = (int)poly.size() - 1; i >= 0; i--) {
    const Num& c = poly[i];
    if (c.n == 0) continue;
    bool negative = c.n < 0;
    int64_t an = negative ? -c.n : c.n;
    std::string body;
    bool asDec = !frac && c.d != 1;
    if (i == 0) {
      if (asDec) body = fmtDouble((double)an / (double)c.d);
      else {
        snprintf(buf, sizeof(buf), c.d == 1 ? "%lld" : "%lld/%lld", (long long)an, (long long)c.d);
        body = buf;
      }
    } else {
      if (asDec) body = fmtDouble((double)an / (double)c.d);
      else if (an != 1) {
        snprintf(buf, sizeof(buf), "%lld", (long long)an);
        body = buf;
      }
      body += "x";
      if (i > 1) {
        snprintf(buf, sizeof(buf), "^%d", i);
        body += buf;
      }
      if (!asDec && c.d != 1) {
        snprintf(buf, sizeof(buf), "/%lld", (long long)c.d);
        body += buf;
      }
    }
    if (out.empty()) out = negative ? "-" + body : body;
    else out += (negative ? "-" : "+") + body;
  }
  return out.empty() ? "0" : out;
}


std::string solvePoly(const Poly& p) {
  if (p.empty()) return "Любое x";
  size_t deg = p.size() - 1;
  if (deg == 0) return "Нет решений";
  if (deg == 1) return "x=" + fmt(divn(neg(p[0]), p[1]), g_frac);
  if (deg == 2) return solveQuad(p[2], p[1], p[0]);
  fail("Степень больше 2");
  return "";
}

bool hasVarX(const std::string& s) {
  size_t i = 0;
  while (i < s.size()) {
    if (isAlphaC(s[i])) {
      size_t j = i;
      while (j < s.size() && isAlphaC(s[j])) j++;
      if (j - i == 1 && s[i] == 'x') return true;
      i = j;
    } else {
      i++;
    }
  }
  return false;
}


// Список чисел без stat(): "2,4,4,5" или "2 4 4 5"
bool splitList(const std::string& raw, std::vector<std::string>& parts) {
  parts.clear();
  int depth = 0;
  bool sep = false;
  std::string cur;
  for (char c : raw) {
    if (c == '(') depth++;
    else if (c == ')') depth--;
    if ((c == ',' || c == ';') && depth == 0) {
      parts.push_back(cur);
      cur.clear();
      sep = true;
    } else {
      cur += c;
    }
  }
  parts.push_back(cur);
  if (sep) {
    std::vector<std::string> out;
    for (const std::string& p : parts) {
      std::string t;
      for (char c : p)
        if (c != ' ') t += c;
      if (!t.empty()) out.push_back(t);
    }
    parts = out;
    return parts.size() >= 2;
  }
  parts.clear();
  cur.clear();
  for (char c : raw) {
    if (c == ' ') {
      if (!cur.empty()) parts.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  if (!cur.empty()) parts.push_back(cur);
  if (parts.size() < 2) return false;
  for (const std::string& p : parts) {
    bool digit = false;
    for (char c : p) {
      if (isDigC(c)) digit = true;
      else if (c != '.' && c != '/' && c != '-') return false;
    }
    if (!digit) return false;
  }
  return true;
}
// ==================== Системы счисления ====================
int digitVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
  if (c >= 'a' && c <= 'z') return c - 'a' + 10;
  return -1;
}

char digitChar(int d) {
  if (d < 10) return '0' + d;
  return 'A' + (d - 10);
}

Num fnConv(int64_t from, int64_t to, const std::string& x) {
  if (from < 2 || from > 36 || to < 2 || to > 36) { fail("СС 2..36"); return mkI(0); }
  if (x.empty()) { fail("Синтаксис"); return mkI(0); }

  bool neg = false;
  size_t p = 0;
  if (x[0] == '-') { neg = true; p = 1; }

  unsigned long long iv = 0;
  for (; p < x.size(); p++) {
    int d = digitVal(x[p]);
    if (d < 0 || d >= from) { fail("Неверная цифра"); return mkI(0); }
    if (iv > (0xFFFFFFFFFFFFFFFFULL - (unsigned long long)d) / (unsigned long long)from) {
      fail("Слишком большое");
      return mkI(0);
    }
    iv = iv * (unsigned long long)from + (unsigned long long)d;
  }

  if (iv == 0) { g_text = "0"; return mkI(0); }

  std::string out;
  unsigned long long a = iv;
  while (a > 0) {
    int d = (int)(a % (unsigned long long)to);
    out += digitChar(d);
    a /= (unsigned long long)to;
  }
  std::string r;
  if (neg) r += "-";
  for (size_t i = out.size(); i > 0; i--) r += out[i - 1];
  g_text = r;
  return mkI(0);
}

// ==================== Логика и таблицы истинности ====================
bool looksLogicExpr(const std::string& s) {
  std::string low;
  low.reserve(s.size());
  for (char c : s) low += (char)std::tolower((unsigned char)c);

  auto hasWord = [&](const char* w) -> bool {
    size_t len = 0; while (w[len]) len++;
    size_t pos = 0;
    while ((pos = low.find(w, pos)) != std::string::npos) {
      bool left  = (pos == 0) || !isAlphaC(low[pos - 1]);
      bool right = (pos + len == low.size()) || !isAlphaC(low[pos + len]);
      if (left && right) return true;
      pos += len;
    }
    return false;
  };

  if (hasWord("and") || hasWord("or") || hasWord("not") || hasWord("xor")) return true;
  if (s.find('&') != std::string::npos) return true;
  if (s.find('|') != std::string::npos) return true;
  return false;
}

struct LogicParser {
  const std::string& s;
  size_t p;
  const std::vector<bool>& vars;
  bool ok;

  LogicParser(const std::string& str, const std::vector<bool>& v)
    : s(str), p(0), vars(v), ok(true) {}

  char peek() const { return p < s.size() ? s[p] : '\0'; }
  void ws() { while (p < s.size() && s[p] == ' ') p++; }

  bool eatWord(const char* w) {
    ws();
    size_t len = 0; while (w[len]) len++;
    if (p + len > s.size()) return false;
    for (size_t i = 0; i < len; i++) {
      if (std::tolower((unsigned char)s[p + i]) != w[i]) return false;
    }
    if (p + len < s.size() && isAlphaC(s[p + len])) return false;
    p += len;
    return true;
  }

  bool parseAll() {
    bool v = parseOr();
    ws();
    if (ok && p < s.size()) { ok = false; fail("Синтаксис"); }
    return v;
  }

  bool parseOr() {
    bool v = parseXor();
    while (ok) {
      ws();
      if (peek() == '|') { p++; bool r = parseXor(); v = v || r; }
      else if (eatWord("or")) { bool r = parseXor(); v = v || r; }
      else break;
    }
    return v;
  }

  bool parseXor() {
    bool v = parseAnd();
    while (ok) {
      ws();
      if (eatWord("xor")) { bool r = parseAnd(); v = v != r; }
      else break;
    }
    return v;
  }

  bool parseAnd() {
    bool v = parseNot();
    while (ok) {
      ws();
      if (peek() == '&') { p++; bool r = parseNot(); v = v && r; }
      else if (eatWord("and")) { bool r = parseNot(); v = v && r; }
      else break;
    }
    return v;
  }

  bool parseNot() {
    ws();
    if (eatWord("not")) return !parseNot();
    if (peek() == '!') { p++; return !parseNot(); }
    return parsePrimary();
  }

  bool parsePrimary() {
    ws();
    char c = peek();
    if (c == '0') { p++; return false; }
    if (c == '1') { p++; return true; }
    if (c == '(') {
      p++;
      bool v = parseOr();
      ws();
      if (peek() == ')') p++;
      else { ok = false; fail("Синтаксис"); }
      return v;
    }
    if (c >= 'A' && c <= 'Z') {
      p++;
      int idx = c - 'A';
      if (idx < (int)vars.size()) return vars[idx];
      ok = false; fail("Синтаксис");
      return false;
    }
    ok = false; fail("Синтаксис");
    return false;
  }
};

std::string runLogicExpr(const std::string& s) {
  std::vector<int> used(26, 0);
  size_t i = 0;
  while (i < s.size()) {
    char c = s[i];
    if (isAlphaC(c)) {
      size_t j = i;
      while (j < s.size() && isAlphaC(s[j])) j++;
      std::string tok = s.substr(i, j - i);
      std::string lowTok;
      for (char cc : tok) lowTok += (char)std::tolower((unsigned char)cc);
      if (lowTok != "and" && lowTok != "or" && lowTok != "not" && lowTok != "xor") {
        for (char cc : tok) {
          if (cc >= 'A' && cc <= 'Z') used[cc - 'A'] = 1;
          else if (cc >= 'a' && cc <= 'z') used[cc - 'a'] = 1;
        }
      }
      i = j;
    } else i++;
  }

  std::vector<int> varIdx;
  for (int k = 0; k < 26; k++) if (used[k]) varIdx.push_back(k);

  // Без переменных — просто вычисляем 0/1
  if (varIdx.empty()) {
    std::vector<bool> empty;
    LogicParser lp(s, empty);
    bool v = lp.parseAll();
    if (!lp.ok || g_err) return "";
    return v ? "1" : "0";
  }

  int n = (int)varIdx.size();
  if (n > 5) { fail("Макс. 5 переменных"); return ""; }

  int rows = 1 << n;
  std::string out = "@Таблица истинности, n=" + i64s(n) + "\n";
  for (int k = 0; k < n; k++) {
    if (k) out += " ";
    out += (char)('A' + varIdx[k]);
  }
  out += " | F";

  std::vector<bool> vals(26, false);
  for (int row = 0; row < rows; row++) {
    for (int k = 0; k < n; k++) {
      vals[varIdx[k]] = ((row >> (n - 1 - k)) & 1) != 0;
    }
    LogicParser lp(s, vals);
    bool v = lp.parseAll();
    if (!lp.ok || g_err) return "";
    out += "\n";
    for (int k = 0; k < n; k++) {
      if (k) out += " ";
      out += vals[varIdx[k]] ? "1" : "0";
    }
    out += " | ";
    out += v ? "1" : "0";
  }
  return out;
}

}  // namespace
  double evalAtX(const std::string& expr, double x, bool deg) {
  initCtx();
  g_err = nullptr;
  g_text.clear();
  g_frac = false;

  std::string s;
  for (char c : expr) if (c != ' ') s += c;
  if (s.empty()) return std::nan("");

  Parser ps(s, deg);
  ps.plotMode = true;
  ps.plotX = mkD(x);
  Num v = ps.parseAll();
  if (g_err) return std::nan("");
  return dbl(v);
}

std::string evaluate(const std::string& expr, bool deg, bool frac) {
  initCtx();
  g_err = nullptr;
  g_text.clear();
  g_frac = frac;
  // Логические выражения — раньше обычного парсера
  if (looksLogicExpr(expr)) {
    std::string r = runLogicExpr(expr);
    if (g_err) return std::string("Ошибка: ") + g_err;
    return r;
  }
  std::vector<std::string> parts;
  if (!hasVarX(expr) && splitList(expr, parts)) {
    std::vector<Num> vals;
    for (const std::string& t : parts) {
      Parser lp(t, deg);
      vals.push_back(lp.parseAll());
      if (g_err) return std::string("Ошибка: ") + g_err;
    }
    std::string r = solveStat(vals);
    if (g_err) return std::string("Ошибка: ") + g_err;
    return r;
  }

  std::string s;
  for (char c : expr)
    if (c != ' ') s += c;
  if (s.empty()) return "";

  if (hasVarX(s)) {
    size_t eq = s.find('=');
    if (eq != std::string::npos) {  // уравнение: левая часть = правая часть
      std::string ls = s.substr(0, eq), rs = s.substr(eq + 1);
      PolyParser pl(ls), pr2(rs);
      Poly L = pl.parseAll();
      Poly R = pr2.parseAll();
      if (g_err) return std::string("Ошибка: ") + g_err;
      std::string res = solvePoly(padd(L, R, true));
      if (g_err) return std::string("Ошибка: ") + g_err;
      return res;
    }
    PolyParser pp(s);
    Poly pr = pp.parseAll();
    if (g_err) return std::string("Ошибка: ") + g_err;
    return fmtPoly(pr, frac);
  }

  int assign = -1;
  if (s.size() >= 2 && s[0] >= 'A' && s[0] <= 'Z' && s[1] == '=') {
    assign = s[0] - 'A';
    s = s.substr(2);
  }
  // "+5", "*2", "/3", "^2" в начале = действие над предыдущим ответом
  if (!s.empty() && (s[0] == '+' || s[0] == '*' || s[0] == '/' || s[0] == '^')) s = "ans" + s;

  Parser ps(s, deg);
  Num v = ps.parseAll();
  if (g_err) return std::string("Ошибка: ") + g_err;
  if (!g_text.empty()) return g_text;
  ctx_ans = v;
  if (assign >= 0) ctx_vars[assign] = v;
  return fmt(v, frac);
}

}  // namespace calc