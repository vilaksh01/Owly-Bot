// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Drawing into memory: shapes, fonts and pictures. The library is M5Stack's M5GFX, which draws without knowing the board. A
// port may keep it, or give these names to something else that has the same calls.
#pragma once
#include <M5GFX.h>

using Canvas = M5Canvas;
using Surface = lgfx::LovyanGFX;  // a canvas, or the panel itself

const auto CENTRE = lgfx::middle_center, TOP_LEFT = lgfx::top_left;

const lgfx::IFont* canvasFont(int size);  // 1 (small) to 4
