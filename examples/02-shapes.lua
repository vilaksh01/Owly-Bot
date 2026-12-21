-- 2. Shapes: an owl made of circles and a triangle.
-- x goes right, y goes down. The screen is 320 wide and 210 tall.
local body, eye = 0xF0342B, 0xFFFFFF
while true do
  owly.cls(0x101014)
  owly.disc(160, 110, 80, body)
  owly.tri(96, 60, 100, 12, 135, 40, body)      -- ears
  owly.tri(224, 60, 220, 12, 185, 40, body)
  owly.disc(130, 95, 26, eye)
  owly.disc(190, 95, 26, eye)
  owly.disc(130, 95, 11, 0x101014)
  owly.disc(190, 95, 11, 0x101014)
  owly.tri(150, 120, 170, 120, 160, 140, 0xFFB020)  -- beak
  owly.flip()
end
