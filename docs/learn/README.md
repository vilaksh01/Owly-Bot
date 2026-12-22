<h1 align="center"><img src="../../docs/images/brand/pages/docs-learn-readme.svg" alt="Learn to program with Owly" width="100%"></h1>

These seven short programs take you from your first line of code to a small virtual pet. Each one
runs on Owly's screen and teaches one new idea. You do not need any experience. They suit
children from about nine years old, with an adult nearby to help.

## Getting ready

1. Connect Owly to your computer with Bluetooth and start the bridge. The
   [user guide](../USER_GUIDE.md) shows how.
2. Open the first program in any text editor.
3. Run the command below. From then on, every time you save the file, Owly runs the new version.

       python3 bridge/owly.py watch examples/01-hello.lua

You can also do this without installing anything. Open Owly's web page, choose
**Scripts > + App**, paste a program in and press **Run**.

If you do not have an Owly yet, the simulator runs the same programs in your browser:

    pip install -r tools/requirements.txt
    python3 tools/simulate.py examples/01-hello.lua

## How these programs work

Each program draws a picture, shows it on the screen with `owly.flip()`, and then starts again.
This happens about 30 times a second. If you change something a little each time, it looks like it
is moving.

    while true do
      owly.cls(0x101014)                                  -- clear the screen
      owly.text(160, 100, "Hello!", 0xFFFFFF, 4, true)    -- draw
      owly.flip()                                         -- show it
    end

The screen is 320 points wide and 210 points tall, and the point `0, 0` is in the top left corner.
Colours are written as `0xRRGGBB`, which means the amounts of red, green and blue. To stop a
program, touch the left circle under the screen.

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

Owly tells you which line has the mistake. Look at that line and the one above it. Very often an
`end` or a bracket is missing. Your last working version keeps running while you fix it.

## What next

All the commands are listed in [Scripts and apps](../USER_GUIDE.md#scripts-and-apps). If you make
something you like, we would love to [see it](../COMMUNITY.md).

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
