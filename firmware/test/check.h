// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What a test is written with. TEST(name) { ... } registers itself, and CHECK(what) says what has to be true. A check that
// fails is reported with its place, and the test goes on, so one run shows everything that is wrong.
#pragma once

struct Test {
  Test(const char* file, const char* name, void (*body)());
  const char* file;
  const char* name;
  void (*body)();
  Test* next;
};

void checkFailed(const char* file, int line, const char* what);

// Numbers that look random and are the same on every computer, which the C library's are not: 0 to 2^31 - 1.
void testSeed(unsigned seed);
int testRandom();

#define TEST(name)                                    \
  static void name();                                 \
  static Test name##Registered(__FILE__, #name, name); \
  static void name()

#define CHECK(what)                                     \
  do {                                                  \
    if (!(what)) checkFailed(__FILE__, __LINE__, #what); \
  } while (0)
