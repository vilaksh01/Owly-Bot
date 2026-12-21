-- 1. Hello: words on the screen.
while true do
  owly.cls(0x101014)
  owly.text(160, 90, "Hello!", 0xFFFFFF, 4, true)
  owly.text(160, 135, "I made this", 0x9C9CA6, 2, true)
  owly.flip()
end
