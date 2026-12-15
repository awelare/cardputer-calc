#pragma once
#include <string>

namespace calc {
    std::string evaluate(const std::string& expr, bool deg, bool frac);
    // Вычислить выражение с подстановкой x. Возвращает NaN при ошибке.
    double evalAtX(const std::string& expr, double x, bool deg);
}  // namespace calc