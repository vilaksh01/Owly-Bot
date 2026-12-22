// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Scientific calculator maths. Plain C++, so it can be tested on a computer.
//
// Accepts: + - * / ^ ! % ( ) numbers, pi, e, ans, sin cos tan asin acos atan ln log sqrt.
// "2pi" and "3(4+1)" multiply. Missing closing brackets are assumed at the end.
#pragma once

bool calcEval(const char* expression, bool degrees, double ans, double& result);
void calcFormat(double value, char* out, int size);
