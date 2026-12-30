// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/calc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

namespace {

const double TURN = 3.14159265358979323846;

struct Parser {
  const char* s;
  bool degrees;
  double ans;
  bool ok;
  int depth;

  bool eat(const char* word) {
    size_t n = strlen(word);
    if (strncmp(s, word, n)) return false;
    s += n;
    return true;
  }
  double fail() {
    ok = false;
    return 0;
  }

  double expression() {
    double v = term();
    while (ok) {
      if (eat("+")) v += term();
      else if (eat("-")) v -= term();
      else break;
    }
    return v;
  }

  bool startsValue() const {
    return (*s >= '0' && *s <= '9') || *s == '.' || *s == '(' || (*s >= 'a' && *s <= 'z');
  }

  double term() {
    double v = signedValue();
    while (ok) {
      if (eat("*")) v *= signedValue();
      else if (eat("/")) v /= signedValue();
      else if (startsValue()) v *= signedValue();  // 2pi, 3(4+1)
      else break;
    }
    return v;
  }

  double signedValue() {
    if (++depth > 40) return fail();
    double v;
    if (eat("-")) v = -signedValue();  // -2^2 is -4
    else if (eat("+")) v = signedValue();
    else {
      v = postfix();
      if (eat("^")) v = pow(v, signedValue());  // right to left
    }
    depth--;
    return v;
  }

  double postfix() {
    double v = value();
    while (ok) {
      if (eat("!")) {
        if (v < 0 || v > 170 || v != floor(v)) return fail();
        double f = 1;
        for (int i = 2; i <= (int)v; i++) f *= i;
        v = f;
      } else if (eat("%")) {
        v /= 100;
      } else {
        break;
      }
    }
    return v;
  }

  double closed() {
    double v = expression();
    if (!eat(")") && *s) return fail();
    return v;
  }

  double value() {
    if (eat("(")) return closed();
    if ((*s >= '0' && *s <= '9') || *s == '.') {
      std::string digits;  // copied, as strtod would also take the "e" of 2e
      while ((*s >= '0' && *s <= '9') || *s == '.') digits += *s++;
      char* end;
      double v = strtod(digits.c_str(), &end);
      return *end ? fail() : v;
    }
    static const char* const names[] = {"asin(", "acos(", "atan(", "sin(", "cos(", "tan(", "ln(", "log(", "sqrt("};
    for (int f = 0; f < 9; f++) {
      if (!eat(names[f])) continue;
      double x = closed(), unit = degrees ? TURN / 180 : 1;
      switch (f) {
        case 0: return asin(x) / unit;
        case 1: return acos(x) / unit;
        case 2: return atan(x) / unit;
        case 3: return sin(x * unit);
        case 4: return cos(x * unit);
        case 5: return fabs(cos(x * unit)) < 1e-12 ? fail() : tan(x * unit);
        case 6: return log(x);
        case 7: return log10(x);
        default: return sqrt(x);
      }
    }
    if (eat("pi")) return TURN;
    if (eat("ans")) return ans;
    if (eat("e")) return 2.71828182845904523536;
    return fail();
  }
};

}  // namespace

bool calcEval(const char* expression, bool degrees, double ans, double& result) {
  Parser p = {expression, degrees, ans, true, 0};
  double v = p.expression();
  if (!p.ok || *p.s || !isfinite(v)) return false;
  result = fabs(v) < 1e-12 ? 0 : v;  // sin(180) is zero, not 1.2e-16
  return true;
}

void calcFormat(double value, char* out, int size) { snprintf(out, size, "%.10g", value); }
