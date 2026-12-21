-- 3. Movement: change a number a little, draw again, repeat.
local x, y = 160, 105
local dx, dy = 4, 3
while true do
  x, y = x + dx, y + dy
  if x < 14 or x > 306 then dx = -dx end
  if y < 14 or y > 196 then dy = -dy end
  owly.cls(0x101014)
  owly.disc(x, y, 14, 0x2BE35A)
  owly.flip()
end
