// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/calc.h"

#include <math.h>
#include <string.h>

#include <initializer_list>
#include <string>

#include "test/check.h"

static bool near(const char* expression, double want) {
  double got = 0;
  return calcEval(expression, true, 7, got) && fabs(got - want) < 1e-9;
}

TEST(calculator) {
  CHECK(near("2+3*4", 14));
  CHECK(near("2pi", 6.283185307179586));
  CHECK(near("3(4+1", 15));  // a missing bracket is assumed
  CHECK(near("sin(90)", 1));
  CHECK(near("5!", 120));
  CHECK(near("ans+1", 8));
  double r = 0;
  CHECK(!calcEval("", true, 0, r));
  CHECK(!calcEval("2+*", true, 0, r));
  char text[24];
  calcFormat(0.1 + 0.2, text, sizeof(text));
  CHECK(!strcmp(text, "0.3"));
  // Long or deeply nested input must fail cleanly, never overflow.
  char deep[2000];
  memset(deep, '(', sizeof(deep) - 1);
  deep[sizeof(deep) - 1] = 0;
  calcEval(deep, true, 0, r);
  char tiny[4];
  calcFormat(123456789.0, tiny, sizeof(tiny));
  CHECK(strlen(tiny) < sizeof(tiny));
}

TEST(calculatorRulesOfOrder) {
  CHECK(near("5-3-1", 1) && near("12/4/3", 1) && near("+3--2", 5));
  CHECK(near("-2^2", -4) && near("2^-1", 0.5) && near("2^3^2", 512));
  CHECK(near("50%", 0.5) && near("200*10%", 20) && near("3!!", 720));
  CHECK(near(".5+5.", 5.5) && near("2(3)(4)", 24) && near("2e", 2 * 2.718281828459045));
}

TEST(calculatorFunctions) {
  CHECK(near("asin(1)", 90) && near("acos(0)", 90) && near("atan(1)", 45));
  CHECK(near("cos(60)", 0.5) && near("tan(45)", 1) && near("sin(180)", 0));
  CHECK(near("ln(e)", 1) && near("log(1000)", 3) && near("sqrt(9)", 3));
  double r = 0;
  CHECK(calcEval("sin(pi/2)", false, 0, r) && fabs(r - 1) < 1e-9);
  CHECK(calcEval("atan(1)*4", false, 0, r) && fabs(r - 3.141592653589793) < 1e-9);
}

TEST(calculatorRefusesWhatHasNoAnswer) {
  double r = 0;
  for (const char* wrong : {"1/0", "0/0", "tan(90)", "ln(0)", "log(-1)", "sqrt(-1)", "asin(2)", "(-1)!", "1.5!", "171!", "9^999",
                            "1.2.3", ".", ")", "2)", "(2+", "sin", "sin()", "2@3", "@"})
    CHECK(!calcEval(wrong, true, 0, r));
  CHECK(calcEval("170!", true, 0, r) && r > 7e306);  // the last that fits
}

TEST(calculatorNeverSplitsALongNumber) {
  CHECK(near("1000000000000000000000000000000", 1e30));  // 31 digits
  CHECK(near("0.10000000000000000000000000000000000001", 0.1));
  double r = 0;
  CHECK(calcEval("100000000000000000000000000000000000", true, 0, r) && fabs(r / 1e35 - 1) < 1e-9);  // 36
}

TEST(calculatorStopsAtItsDepth) {
  double r = 0;
  std::string deep = std::string(39, '(') + "1" + std::string(39, ')');
  CHECK(calcEval(deep.c_str(), true, 0, r) && r == 1);
  CHECK(!calcEval(("((" + deep + "))").c_str(), true, 0, r));
}
