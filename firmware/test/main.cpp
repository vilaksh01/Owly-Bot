// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Runs the tests and reports them in the Test Anything Protocol (testanything.org), which people and build servers can
// read. With words after the command, only the tests with one of them in their file or name.
#include <stdio.h>
#include <string.h>

#include <random>

#include "test/check.h"

static Test* first = nullptr;
static int wrong = 0;

Test::Test(const char* file, const char* name, void (*body)()) : file(file), name(name), body(body), next(first) {
  first = this;
}

void checkFailed(const char* file, int line, const char* what) {
  printf("# %s:%d: %s\n", file, line, what);
  wrong++;
}

static std::mt19937 numbers;
void testSeed(unsigned seed) { numbers.seed(seed); }
int testRandom() { return (int)(numbers() >> 1); }

static bool chosen(const Test& test, int words, char** word) {
  if (!words) return true;
  for (int i = 0; i < words; i++)
    if (strstr(test.file, word[i]) || strstr(test.name, word[i])) return true;
  return false;
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);  // a crash must not take the report with it
  int ran = 0, failed = 0;
  for (Test* test = first; test; test = test->next) {
    if (!chosen(*test, argc - 1, argv + 1)) continue;
    wrong = 0;
    testSeed(1);
    test->body();
    printf("%s %d - %s: %s\n", wrong ? "not ok" : "ok", ++ran, test->file, test->name);
    failed += wrong != 0;
  }
  printf("1..%d\n", ran);
  if (!ran) printf("# no test has that name\n");
  return failed || !ran;
}
