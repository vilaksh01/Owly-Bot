-- 7. A pet of your own. Feed it by touching it; it gets hungry again.
-- What it remembers is kept on the card, so it is still there tomorrow.
local food = tonumber(owly.read("pet-food") or "") or 50
local last = owly.millis()
while true do
  if owly.millis() - last > 3000 then  -- a little hungrier every three seconds
    last = owly.millis()
    food = math.max(0, food - 1)
  end
  if owly.tapped() then
    food = math.min(100, food + 10)
    owly.tone(660, 60)
    owly.write("pet-food", tostring(food))
  end

  local happy = food > 40
  owly.cls(0x101014)
  owly.disc(160, 112, 66, happy and 0x2BE35A or 0x6B6B75)
  owly.disc(137, 100, 9, 0x101014)
  owly.disc(183, 100, 9, 0x101014)
  if happy then
    owly.line(138, 135, 160, 148, 0x101014, 6)
    owly.line(160, 148, 182, 135, 0x101014, 6)
  else
    owly.line(140, 146, 180, 146, 0x101014, 6)
  end
  owly.text(160, 20, happy and "Yum" or "Feed me", 0xFFFFFF, 2, true)
  owly.box(60, 188, 200, 12, 0x9C9CA6, 6)
  owly.fill(60, 188, math.max(12, food * 2), 12, 0xF0342B, 6)
  owly.flip()
end
