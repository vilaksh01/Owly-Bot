-- 5. Tilt: roll a marble by leaning Owly. Reach the ring.
local x, y, vx, vy = 40, 40, 0, 0
local goal = {x = 250, y = 150}
local score = 0
while true do
  local tx, ty = owly.tilt()
  vx = (vx - tx * 1.4) * 0.94
  vy = (vy + ty * 1.4) * 0.94
  x = math.max(10, math.min(310, x + vx))
  y = math.max(10, math.min(200, y + vy))
  if math.abs(x - goal.x) < 12 and math.abs(y - goal.y) < 12 then
    score = score + 1
    owly.tone(880, 80)
    owly.buzz(60)
    goal.x, goal.y = math.random(30, 290), math.random(40, 180)
  end
  owly.cls(0x101014)
  owly.text(12, 10, "Score " .. score, 0x9C9CA6, 2)
  owly.circle(goal.x, goal.y, 16, 0x2BE35A)
  owly.disc(math.floor(x), math.floor(y), 10, 0xFFFFFF)
  owly.awake()
  owly.flip()
end
