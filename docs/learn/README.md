<h1 align="center"><img src="../../docs/images/brand/pages/docs-learn-readme.svg" alt="Learn to program with Owly" width="100%"></h1>

Would you like to make the owl say your name? Or build a tiny pet of your own? Start here.

There are seven small programs. Each one teaches you one new thing, and each one works as soon as you run it. You don't
need to know anything about programming. If you are about nine or older, you can do them with a grown-up nearby.

## Getting ready

The easiest way is Owly's own web page. There is nothing to install.

1. Turn on Wi-Fi on Owly and scan the code with your computer or tablet.
2. Choose **Code > + App**.
3. Paste in the first program and press **Run**. Look at Owly!

If you like writing on your computer instead, connect Owly with Bluetooth, start the bridge
([here is how](../USER_GUIDE.md)) and run this. Owly will run your program again every time you save it.

    python3 bridge/owly.py watch examples/01-hello.lua

No Owly yet? You can still play. This runs the same programs in your browser:

    pip install -r tools/requirements.txt
    python3 tools/simulate.py examples/01-hello.lua

## How these programs work

Think of a flip book. You draw a picture, show it, then draw the next one a tiny bit different. Do that fast enough and
things seem to move. Your program does the same, about 30 times a second.

    while true do
      owly.cls(0x101014)                                  -- clear the screen
      owly.text(160, 100, "Hello!", 0xFFFFFF, 4, true)    -- draw
      owly.flip()                                         -- show it
    end

`owly.flip()` is the moment you turn the page.

The screen is 320 points wide and 210 tall. The point `0, 0` is the top left corner. A colour is written as `0xRRGGBB`:
how much red, green and blue to mix. `0xFF0000` is bright red. To stop a program, touch the left circle under the screen.

## The programs

| | Program | What you learn | Something to try |
|---|---|---|---|
| 1 | [Hello](../../examples/01-hello.lua) | Writing words in colour | Write your own name, bigger |
| 2 | [Shapes](../../examples/02-shapes.lua) | Placing things on the screen | Give the owl a hat |
| 3 | [Movement](../../examples/03-move.lua) | Numbers that change | Add a second ball |
| 4 | [Paint](../../examples/04-paint.lua) | Using touch | Draw with a thicker line |
| 5 | [Tilt](../../examples/05-tilt.lua) | Using the motion sensor | Add a wall |
| 6 | [Music](../../examples/06-music.lua) | Sound and lights | Make it play a tune by itself |
| 7 | [Pet](../../examples/07-pet.lua) | Saving information | Teach the pet to sleep |

## If something goes wrong

Don't worry, this happens to everyone. Owly tells you which line it got stuck on. Look at that line and the one above it.
Often an `end` or a bracket is missing. While you fix it, the last version that worked keeps running.

## What next

Change things! Make the ball bigger, or the words pink. You won't break Owly by trying. All the commands are listed in
[Scripts and apps](../USER_GUIDE.md#scripts-and-apps). When you have made something you like,
[we would love to see it](../COMMUNITY.md).

## More projects

Each of these is a few lines of Lua. The calls are in the [user guide](../USER_GUIDE.md#scripts-and-apps).

| Project | Calls to use |
|---|---|
| A dice you roll by shaking | `owly.tilt()`, `owly.text()` |
| A game of catching a dot | `owly.touch()`, `owly.disc()` |
| A spirit level | `owly.tilt()`, `owly.line()` |
| A mood lamp | `owly.light()`, `owly.tapped()` |
| A desk doorbell | `owly.tone()`, `owly.show()` |
| Today's weather | `owly.online()`, `owly.get()` |

If you make one, add it to `examples/community/` ([COMMUNITY.md](../COMMUNITY.md)).

<!-- owly:footer -->
<p align="center"><img src="../../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../../README.md">Owly</a> &nbsp;·&nbsp; <a href="../../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../../CONTRIBUTING.md">Contribute</a></p>
