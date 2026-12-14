#pragma once
#include <string>

namespace calc {
// Вычисляет выражение. Возвращает текст результата или "Err: ..." при ошибке.
// deg: true = градусы; frac: true = дроби (1/3), false = десятичные (0.3333333333).
std::string evaluate(const std::string& expr, bool deg, bool frac);
}  // namespace calc
