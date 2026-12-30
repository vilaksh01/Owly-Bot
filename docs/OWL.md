<h1 align="center"><img src="../docs/images/brand/pages/docs-owl.svg" alt="The owl" width="100%"></h1>

The owl on Owly's screens has 23 moods. It picks one from what is happening: your agents, your music, the battery, the time of
day, how it is held, and how long it has been since you touched it. When nothing else is going on, it takes turns through the
idle faces.

![Every face the owl makes](images/owl-faces.png)

## Every mood

The number is the mood's place in `Mood` in [`core/owl/owl_mind.h`](../firmware/src/core/owl/owl_mind.h), and what the `owl N` command
on the USB console shows.

| # | Mood | What brings it out |
|---|---|---|
| 0 | Awake | The plain face between moods |
| 1 | Wink (left) | Idle. One of the faces it takes in turn when nothing else is going on |
| 2 | Happy | Idle. Also the greeting on a morning after a day away, when it is stood upright, and when your computer has finished more than a minute of hard work |
| 3 | Blink twice | Idle. Also what it does when it wakes from sleep by itself |
| 4 | Surprised | An agent is waiting for you, or a new request arrives |
| 5 | Wink (right) | Idle |
| 6 | Asleep | Face down, at bedtime, in the hours you are usually away, or lying flat and untouched for ten minutes |
| 7 | Angry | You shake it again within fifteen seconds of the last shake |
| 8 | Sad | The battery is low |
| 9 | Focused | An agent is working, or your computer is working hard |
| 10 | Side-eye | You have five or more unread messages, or it is turned on its side |
| 11 | Dizzy | You shake it, or hang it upside down |
| 12 | Love | A session finishes, or it has not seen you for two days or more |
| 13 | Yawn | Idle. Also late at night, when you lay it flat, and after twenty minutes untouched |
| 14 | Curious | An agent is waiting, you pick it up, or it is upside down |
| 15 | Looking | A new message arrives, or you are usually here by now and it has been twenty minutes |
| 16 | Playful | You wake it the first time, it is upside down, or the music is loud and full |
| 17 | Grumpy | You wake it again and again, or wake it late at night |
| 18 | Hot | The power chip is above 62 degrees. Being warm from charging, about 45, does not count |
| 19 | Groove | Music starts playing. It nods, and on the beat if the microphone is on |
| 20 | Charging | You plug in the cable |
| 21 | Low | The battery reaches 20 percent, and again at 10. Each is said once |
| 22 | Full | The battery is full on the cable |

A mood lasts from under a second (the winks) to twelve seconds (sleep), and Groove and Asleep carry on for as long as the
reason does. Some have a sound and a light pattern of their own: playful, grumpy, dizzy, angry and curious, and the ones that
announce something, such as a waiting agent or a low battery.

## Time and habits

The owl learns which hours you usually use it. After a few days it knows when you are usually around, so it looks for you if you
are late, and sleeps through the hours you are never there. You choose when it goes to bed and how long it sleeps in Settings.
It keeps this on the device, and nothing leaves it.

## Look at them yourself

With Owly on USB, `owl 0` to `owl 22` shows each one for thirty seconds. The picture above is made that way by
`tools/pictures/owl_faces.py`, which takes every face from a real device and retakes any that were caught mid-blink.

## Add a mood

Name it in `core/owl/owl_mind.h`, give it a time in `owlMoodMs`, decide what brings it out in `owlNext` or `owlMoved`, and draw
its eyes in `ui/owl_face.cpp`. The rules are plain C++ with no hardware, so a test in `firmware/test/core/owl/owl_mind_test.cpp` can check
them on your computer. [EXTENDING.md](EXTENDING.md) lists the rest of what you can change.

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
