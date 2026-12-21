-- 4. Touch: draw with your finger. The right circle wipes the page.
local colours = {0xF0342B, 0xFF7A1A, 0x1E8BFF, 0x8B5CF6, 0x2BE35A}
local ink, last = 1, nil
owly.cls(0x101014)
while true do
  local x, y = owly.touch()
  if x then
    if last then owly.line(last.x, last.y, x, y, colours[ink], 8) end
    last = {x = x, y = y}
  elseif last then
    last = nil
    ink = ink % #colours + 1  -- next colour for the next stroke
  end
  if owly.button() then owly.cls(0x101014) end
  owly.flip()
end
