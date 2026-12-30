// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "script/examples.h"

#include <Arduino.h>
#include <SD.h>

#include "core/store.h"

static const char* const EXAMPLES[][2] = {
    {"hello.lua", R"(-- A greeting: banner, chime and lights.
owly.light(0x7020FF, 1200)
owly.tone(880, 120) owly.wait(140) owly.tone(1320, 180)
owly.show("Hello", "Battery " .. owly.battery() .. "%  " .. owly.time())
)"},
    {"rainbow.lua", R"(-- Side lights through the colours. Stop it from the Scripts screen.
local colours = {0xFF1030, 0xFF7000, 0xF0F000, 0x00F050, 0x00E0C0, 0x1060FF, 0x7020FF}
for round = 1, 5 do
  for _, c in ipairs(colours) do
    owly.light(c, 500)
    owly.wait(350)
  end
end
owly.light(0, 0)
)"},
    {"tilt.lua", R"(-- Tilt left or right: the lights change colour. Runs for 20 seconds.
local stop = owly.millis() + 20000
while owly.millis() < stop do
  local x = owly.tilt()
  owly.light(x > 0.25 and 0x1060FF or x < -0.25 and 0xFF7000 or 0x00F050, 300)
  owly.wait(100)
end
)"},
    {"web.lua", R"(-- Needs Wi-Fi: join a network first. Change the address to your own webhook.
local status, reply = owly.get("http://example.com")
print("status", status)
print(reply:sub(1, 200))
)"},
};

static const char* const APP_EXAMPLES[][2] = {
    {"bounce.lua", R"(-- owly:bundled 3 (delete this line to keep your own changes)
-- icon: ball
-- Tilt Owly to roll the ball.
local x, y, vx, vy = 160, 105, 0, 0
local function wall(p, v, low, high)
  if p < low or p > high then
    if math.abs(v) > 2 then owly.buzz(20) end
    return math.max(low, math.min(high, p)), -v * 0.7
  end
  return p, v
end
while true do
  local ax, ay = owly.tilt()
  vx, vy = (vx - ax * 0.9) * 0.98, (vy + ay * 0.9) * 0.98
  x, vx = wall(x + vx, vx, 14, 306)
  y, vy = wall(y + vy, vy, 14, 196)
  owly.cls(0x101014)
  owly.disc(x, y, 14, 0xFF5A1F)
  owly.flip()
  owly.awake()
end
)"},
    {"sketch.lua", R"(-- owly:bundled 5 (delete this line to keep your own changes)
-- icon: palette
-- Draw with your finger. Pick a colour or the eraser; Clear or the right circle starts again.
local paper, bar = 0x101014, 0x1C1C22
local colours = {0xFFFFFF, 0xFF5A1F, 0x32D74B, 0x0A84FF, 0xFFD60A}
local eraser = #colours + 1
local pick, lx, ly = 1, nil, nil
local function tools()
  owly.fill(0, 170, 320, 40, bar, 0)
  for i = 1, eraser do
    local x = i < eraser and 34 * i - 10 or 204
    if i == pick then owly.disc(x, 190, 17, 0x6B6B74) end
    if i < eraser then
      owly.disc(x, 190, 12, colours[i])
    else
      owly.fill(x - 11, 182, 22, 16, 0xFF8FA3, 4)
      owly.fill(x - 11, 182, 8, 16, 0xF4F4F6, 3)
    end
  end
  owly.text(276, 190, "Clear", 0xFFFFFF, 2, true)
end
local function fresh()
  owly.cls(paper)
  tools()
end
fresh()
while true do
  local tx, ty = owly.tapped()
  if tx and ty >= 170 then
    if tx < 177 then pick = math.max(1, math.min(#colours, (tx - 7) // 34 + 1)) tools()
    elseif tx < 232 then pick = eraser tools()
    else fresh() end
  end
  local x, y = owly.touch()
  if not x or y >= 170 then
    lx, ly = nil, nil
  else
    if pick == eraser then
      owly.line(lx or x, ly or y, x, y, paper, 24)
      if y > 154 then tools() end
    else
      owly.line(lx or x, ly or y, x, y, colours[pick], 6)
    end
    lx, ly = x, y
  end
  if owly.button() then fresh() end
  owly.flip()
end
)"},
    {"dice.lua", R"(-- owly:bundled 4 (delete this line to keep your own changes)
-- icon: dice
-- A die that tumbles, bounces and settles. Tap it, or press the right circle.
local sin, cos, pi, abs = math.sin, math.cos, math.pi, math.abs
local COS, SIN = {}, {}
for k = 1, 6 do COS[k], SIN[k] = cos(k * pi / 3), sin(k * pi / 3) end
local function cross(a, b) return {a[2]*b[3]-a[3]*b[2], a[3]*b[1]-a[1]*b[3], a[1]*b[2]-a[2]*b[1]} end
-- rotate v about the unit axis k by angle t
local function turn(v, k, t)
  local c, s = cos(t), sin(t)
  local d = (k[1]*v[1] + k[2]*v[2] + k[3]*v[3]) * (1 - c)
  local x = cross(k, v)
  return {v[1]*c + x[1]*s + k[1]*d, v[2]*c + x[2]*s + k[2]*d, v[3]*c + x[3]*s + k[3]*d}
end
-- each face: which way it looks, its two edges, and where its spots sit
local faces = {
  {n={0,0,1},  u={1,0,0},  v={0,1,0},  spots={{0,0}}},
  {n={1,0,0},  u={0,0,-1}, v={0,1,0},  spots={{-1,-1},{1,1}}},
  {n={0,1,0},  u={1,0,0},  v={0,0,-1}, spots={{-1,-1},{0,0},{1,1}}},
  {n={0,-1,0}, u={1,0,0},  v={0,0,1},  spots={{-1,-1},{1,-1},{-1,1},{1,1}}},
  {n={-1,0,0}, u={0,0,1},  v={0,1,0},  spots={{-1,-1},{1,-1},{0,0},{-1,1},{1,1}}},
  {n={0,0,-1}, u={-1,0,0}, v={0,1,0},  spots={{-1,-1},{1,-1},{-1,0},{1,0},{-1,1},{1,1}}}}
-- turning that brings each face to the front
local front = {{{0,1,0},0}, {{0,1,0},-pi/2}, {{1,0,0},pi/2}, {{1,0,0},-pi/2}, {{0,1,0},pi/2}, {{0,1,0},pi}}

local function draw(value, axis, spin, cx, cy, height, label)
  local function place(p)
    p = turn(p, front[value][1], front[value][2])  -- result to the front
    p = turn(p, axis, spin)                        -- the tumble, gone when it settles
    p = turn(p, {0,1,0}, -0.42)                    -- look from a little to the side
    p = turn(p, {1,0,0}, 0.42)                     -- and from above
    return p
  end
  -- one rotation for the whole frame, so each point is only a few multiplications
  local X, Y, Z = place({1,0,0}), place({0,1,0}), place({0,0,1})
  local function screen(x, y, z)
    local px = x*X[1] + y*Y[1] + z*Z[1]
    local py = x*X[2] + y*Y[2] + z*Z[2]
    local k = 33 * 5 / (5 - (x*X[3] + y*Y[3] + z*Z[3]))
    return cx + px*k, cy - height - py*k
  end
  owly.cls(0x101014)
  local wide = math.max(26, 90 - height)
  owly.fill(cx - wide/2, cy + 48, wide, 10, 0x000000, 5)  -- shadow
  for i, f in ipairs(faces) do
    local n = place(f.n)
    if n[3] > 0.05 then
      local light = math.max(0, n[1]*-0.35 + n[2]*0.55 + n[3]*0.76)
      local g = math.floor(150 + 100 * light)
      local shade = g * 0x10000 + g * 0x100 + math.min(255, g + 6)
      local function at(u, v)
        return screen(f.n[1] + f.u[1]*u + f.v[1]*v, f.n[2] + f.u[2]*u + f.v[2]*v,
                      f.n[3] + f.u[3]*u + f.v[3]*v)
      end
      local ax, ay = at(-1,-1)
      local bx, by = at(1,-1)
      local qx, qy = at(1,1)
      local dx, dy = at(-1,1)
      owly.tri(ax, ay, bx, by, qx, qy, shade)
      owly.tri(ax, ay, qx, qy, dx, dy, shade)
      owly.line(ax, ay, bx, by, 0x6B6B74, 3) owly.line(bx, by, qx, qy, 0x6B6B74, 3)
      owly.line(qx, qy, dx, dy, 0x6B6B74, 3) owly.line(dx, dy, ax, ay, 0x6B6B74, 3)
      -- a face's own two edges on screen: each dot then costs a little arithmetic, not a
      -- fresh projection of every point, which was most of each frame
      local ox, oy = at(0, 0)
      local ux, uy = at(1, 0)
      local vx, vy = at(0, 1)
      ux, uy, vx, vy = ux - ox, uy - oy, vx - ox, vy - oy
      local ink = i == 1 and 0xE0301E or 0x14141A
      local r = i == 1 and 0.27 or 0.19
      for _, s in ipairs(f.spots) do
        local mx = ox + s[1]*0.54*ux + s[2]*0.54*vx
        local my = oy + s[1]*0.54*uy + s[2]*0.54*vy
        local px, py = mx + r*ux, my + r*uy
        for k = 1, 6 do
          local c, d = COS[k] * r, SIN[k] * r
          local nx, ny = mx + c*ux + d*vx, my + c*uy + d*vy
          owly.tri(mx, my, px, py, nx, ny, ink)
          px, py = nx, ny
        end
      end
    end
  end
  owly.text(160, 190, label, 0x8A8A93, 2, true)
  owly.flip()
end

local function roll()
  local value = math.random(6)
  local a = {math.random() - 0.5, math.random() - 0.5, math.random() * 0.4}
  local len = math.sqrt(a[1]^2 + a[2]^2 + a[3]^2) + 0.001
  local axis = {a[1]/len, a[2]/len, a[3]/len}
  local turns = (math.random(2) == 1 and 1 or -1) * (4 + math.random() * 2) * pi
  local from = math.random(2) == 1 and -90 or 90
  local start, last = owly.millis(), 1
  while true do
    local p = math.min(1, (owly.millis() - start) / 1500)
    local left = 1 - p
    local hop = cos(p * pi * 3.5)
    if (hop < 0) ~= (last < 0) then
      owly.tone(220 + math.floor(left * 200), 18)
      owly.buzz(15 + math.floor(left * 30))
    end
    last = hop
    draw(value, axis, turns * left^3, 160 + from * left^2, 92, abs(hop) * 45 * left^2, "")
    owly.awake()
    if p >= 1 then break end
  end
  draw(value, axis, 0, 160, 92, 0, "You rolled " .. value)
  owly.tone(880, 90)
  return value
end

math.randomseed(owly.millis())
draw(5, {0,1,0}, 0, 160, 92, 0, "Tap to roll")
while true do
  if owly.tapped() or owly.button() then
    roll()
    owly.tapped()  -- a tap during the roll does not start another
  end
  owly.wait(30)
end
)"},
};

// The number in "-- owly:bundled N" on a file's first line, or 0.
static int bundled(const String& firstLine) {
  return firstLine.startsWith("-- owly:bundled ") ? firstLine.substring(16).toInt() : 0;
}

// Fills a new folder. Later, only replaces a file that still says it is an older bundled one:
// what you have edited or deleted stays that way.
static void writeExamples(const char* folder, const char* const examples[][2], int count) {
  bool made = !SD.exists(folder);
  if (made) SD.mkdir(folder);
  for (int i = 0; i < count; i++) {
    String path = String(folder) + "/" + examples[i][0];
    if (!made) {
      File old = SD.open(path);
      if (!old) continue;  // deleted: it stays deleted
      bool empty = !old.size();  // nothing of yours to lose, so it is put back
      int have = empty ? 0 : bundled(old.readStringUntil('\n'));
      old.close();
      if (!empty && (!have || have >= bundled(String(examples[i][1]).substring(0, 24)))) continue;
    }
    storeWrite(path, examples[i][1]);
  }
}

void examplesWrite(const char* scripts, const char* apps) {
  writeExamples(scripts, EXAMPLES, sizeof(EXAMPLES) / sizeof(*EXAMPLES));
  writeExamples(apps, APP_EXAMPLES, sizeof(APP_EXAMPLES) / sizeof(*APP_EXAMPLES));
}
