// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Scientific calculator. A large light answer, a strip of functions, a flat keypad with one
// accent for operators. The answer shows while you type.
#include "apps/apps.h"
#include "core/calc.h"
#include "ui/ui_kit.h"

LV_FONT_DECLARE(owly_digits_40)

#include "ui/fonts.h"

static String expr;
static double ans = 0;
static bool degrees = true, science = false, solved = false;
static lv_obj_t *line, *result;

static const int KEYS = 20, FUNCTIONS = 8;
static const char* const PAD[KEYS] = {"7", "8", "9", "÷", LV_SYMBOL_BACKSPACE, "4", "5", "6", "×", "( )",
                                      "1", "2", "3", "−", "%",  "0", ".",  "=", "+", "AC"};
static const char* const STRIP[2][FUNCTIONS] = {{"2nd", "DEG", "sin", "cos", "tan", "ln", "log", "√"},
                                                {"2nd", "x²", "xʸ", "1/x", "n!", "π", "e", "ans"}};

static void show() {
  String top = expr;
  top.replace("*", " × ");
  top.replace("/", " ÷ ");
  top.replace("-", "−");
  top.replace("sqrt(", "√(");
  top.replace("pi", "π");
  while (top.length() > 34) {  // keep the end, never half a symbol
    int cut = 1;
    while (cut < (int)top.length() && ((uint8_t)top[cut] & 0xC0) == 0x80) cut++;
    top = top.substring(cut);
  }
  // The DEG/RAD key already says which; the line repeats it only where 2nd hides that key.
  lv_label_set_text(line, top.length() ? top.c_str() : !science ? "" : degrees ? "DEG" : "RAD");
  double v;
  char text[32] = "0";
  bool ok = expr.length() && calcEval(expr.c_str(), degrees, ans, v);
  if (ok) calcFormat(v, text, sizeof(text));
  else if (expr.length()) strcpy(text, solved ? "Error" : "");
  lv_label_set_text(result, text);
  lv_obj_set_style_text_color(result, hex(solved || !expr.length() ? pal->text : pal->dim), 0);
}

static void erase() {
  static const char* const words[] = {"asin(", "acos(", "atan(", "sqrt(", "sin(", "cos(", "tan(", "log(", "ln(", "ans", "pi"};
  for (const char* w : words)
    if (expr.endsWith(w)) {
      expr.remove(expr.length() - strlen(w));
      return;
    }
  if (expr.length()) expr.remove(expr.length() - 1);
}

static void append(const String& t) {
  bool continues = t == "+" || t == "-" || t == "*" || t == "/" || t.startsWith("^") || t == "!" || t == "%";
  if (solved && !continues) expr = "";  // a new sum; an operator carries on from the answer
  solved = false;
  if (expr.length() < 60) expr += t;
}

// "( )" is one key: it closes a bracket that is open after something that can end one, and opens one otherwise.
static const char* bracket() {
  int open = 0;
  for (char c : expr) open += c == '(' ? 1 : c == ')' ? -1 : 0;
  char last = expr.length() ? expr[expr.length() - 1] : 0;
  return open > 0 && (isdigit(last) || last == ')' || last == 'i' || last == 'e') ? ")" : "(";
}

static void solve() {
  double v;
  if (expr.length() && calcEval(expr.c_str(), degrees, ans, v)) {
    char text[32];
    calcFormat(v, text, sizeof(text));
    ans = v;
    expr = text;
  }
  solved = true;
}

static const char* typedBy(const String& k) {
  static const struct {
    const char *key, *types;
  } NAMES[] = {{"×", "*"},     {"÷", "/"},   {"−", "-"}, {"π", "pi"},     {"√", "sqrt("}, {"x²", "^2"}, {"xʸ", "^"},
              {"1/x", "^-1"}, {"n!", "!"}, {"sin", "sin("}, {"cos", "cos("}, {"tan", "tan("}, {"ln", "ln("}, {"log", "log("}};
  for (auto& key : NAMES)
    if (k == key.key) return key.types;
  return k.c_str();  // the key's own name
}

static void press(const String& k) {
  if (k == "2nd" || k == "DEG") {
    bool& flag = k == "2nd" ? science : degrees;
    flag = !flag;
    rebuildPage();
    return;
  }
  if (k == LV_SYMBOL_BACKSPACE) {
    solved = false;
    erase();
  } else if (k == "AC") {
    expr = "";
    solved = false;
  } else if (k == "=") {
    solve();
  } else {
    append(k == "( )" ? bracket() : typedBy(k));
  }
  show();
}

static void onKey(lv_event_t* e) { press(PAD[(int)(intptr_t)lv_event_get_user_data(e)]); }
static void onFunction(lv_event_t* e) { press(STRIP[science][(int)(intptr_t)lv_event_get_user_data(e)]); }
static void onClear(lv_event_t*) { press("AC"); }

static lv_obj_t* key(lv_obj_t* scr, int x, int y, int w, int h, const char* text, const lv_font_t* font,
                     uint32_t ink, uint32_t fill, lv_event_cb_t tapped, int i) {
  lv_obj_t* b = box(scr, x, y, w, h, fill, h / 2);
  lv_obj_set_style_bg_color(b, hex(fill == pal->bg ? pal->card : fill), LV_STATE_PRESSED);
  lv_obj_center(label(b, text, font, ink, 0, 0));
  lv_obj_set_ext_click_area(b, 2);
  pressable(b, tapped, i);
  return b;
}

static void build(lv_obj_t* scr) {
  line = label(scr, "", &owlyFont14, pal->dim, 0, 0);
  lv_obj_align(line, LV_ALIGN_TOP_RIGHT, -16, 29);
  result = label(scr, "", &owly_digits_40, pal->text, 0, 0);
  lv_obj_align(result, LV_ALIGN_TOP_RIGHT, -16, 43);

  box(scr, 12, 85, 296, 1, pal->raised, 0);
  for (int i = 0; i < FUNCTIONS; i++) {
    const char* text = STRIP[science][i];
    bool mode = i == 0 || (!science && i == 1);
    if (!science && i == 1) text = degrees ? "DEG" : "RAD";
    key(scr, 4 + i * 39, 89, 39, 24, text, i == 1 && !science ? &owlyFont12 : &owlyFont14,
        mode ? (i == 0 && science ? PAPER : SIGNAL) : pal->text, i == 0 && science ? SIGNAL : pal->bg,
        onFunction, i);
  }
  box(scr, 12, 116, 296, 1, pal->raised, 0);

  for (int i = 0; i < KEYS; i++) {
    int col = i % 5, row = i / 5;
    const char* text = PAD[i];
    bool equals = !strcmp(text, "="), number = isdigit((uint8_t)text[0]) || text[0] == '.';
    lv_obj_t* b = key(scr, col * 64 + 3, 119 + row * 28, 58, 27, text, number || col == 3 || equals ? &owlyFont20 : &owlyFont16,
                      equals ? PAPER : col >= 3 ? SIGNAL : pal->text, equals ? SIGNAL : pal->bg, onKey, i);
    if (i == 4) holdable(b, onClear);
  }
  show();
}

static void action() { press("2nd"); }

const App calcApp = {"Calculator", build, nullptr, action, nullptr, nullptr, false};
