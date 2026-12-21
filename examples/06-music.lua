-- 6. Sound and light: eight keys. Each one plays a note and colours the side lights.
local notes  = {523, 587, 659, 698, 784, 880, 988, 1047}
local colour = {0xF0342B, 0xFF7A1A, 0xFFD60A, 0x2BE35A, 0x22D3EE, 0x1E8BFF, 0x8B5CF6, 0xFF2A90}
local playing = 0
while true do
  local x = owly.touch()
  local key = x and math.min(8, x // 40 + 1) or 0
  if key ~= playing and key > 0 then
    owly.tone(notes[key], 180)
    owly.light(colour[key], 250)
  end
  playing = key
  owly.cls(0x101014)
  for i = 1, 8 do
    local top = (i == playing) and 30 or 20
    owly.fill((i - 1) * 40 + 2, top, 36, 170, colour[i], 8)
  end
  owly.flip()
end
