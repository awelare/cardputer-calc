#include "engine.h"
#include "calc.h"
#include "help.h"

String evalExpr(const String& expr, bool deg, bool frac) {
  String t = expr;
  t.trim();
  t.toLowerCase();
  if (t == "help" || t == "?") return String("@Справка\n") + HELP_TEXT;
  std::string r = calc::evaluate(std::string(expr.c_str()), deg, frac);
  return String(r.c_str());
}