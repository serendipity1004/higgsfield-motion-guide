# Higgsfield Motion Guide

Plan your camera in a text file. Get a gray-box video with the exact moves, lenses and cuts. Give that video to Muse Video 2 on Higgsfield as a video reference, and it films the real thing on top.

The plan is free. It renders on your own computer in about a minute, with no account and no credits. So you do the creative work first, and you spend credits only on takes that already have the right camera.

## What is inside

| File | What it does |
|---|---|
| `src/motionguide.cpp` | The renderer. One C++ file, no libraries, runs on your CPU. |
| `make_guide.sh` / `make_guide.cmd` | One command for Mac/Linux or Windows: builds the renderer, makes `guide.mp4`, a timing table and one still per shot. |
| `examples/starter.shots` | The smallest film: one object, two shots. Copy it to start. |
| `examples/perfume.shots` | A full 30-second, 8-shot product commercial. |
| `PROMPT.md` | The prompt to paste into Claude Code. Claude writes your `.shots` file from your shot list. |
| `MUSE_PROMPTS.md` | Prompt templates for Muse Video 2 that use the guide. |

## Quick start

You need a C++ compiler and FFmpeg. Both are free. If one is missing, ask Claude: "Help me install a C++ compiler and FFmpeg on my computer."

Mac or Linux:

```
./make_guide.sh examples/perfume.shots
```

Windows:

```
make_guide.cmd examples\perfume.shots
```

You get `out/perfume/guide.mp4`, `out/perfume/plan.txt` and `out/perfume/stills/`.

## The .shots file

One line per instruction. Everything after `#` is a note. Units are meters, degrees and seconds.

```
film 1280 720 24              # width height fps
sun 40 35                     # sun direction and height in degrees
ground 0.40                   # floor brightness, 0 to 1
sky 0.80                      # sky brightness, 0 to 1

box  name x y z width height depth [gray] [turn]   # x z on the floor, y = height of the bottom
ball name x y z radius [gray]                      # y = center of the ball

shot name seconds             # a new shot; cuts land on whole frames
  lens 35 -> 50               # focal length in mm (full frame); one value = no zoom
  cam 4 1.6 5 -> 3 1.4 4      # camera position, start -> end
  look 0 1 0                  # the point the camera looks at
  orbit -40 -> 40             # or: circle the look point (degrees) ...
  radius 3                    #     ... at this distance
  height 1.4 -> 1.2           #     ... and this camera height
  ease inout                  # linear, in, out or inout (default)
  move name x y z -> x y z    # move an object during this shot
  turn name 0 -> 90           # turn an object during this shot
```

Use `cam` or `orbit` in each shot, never both. Any value can stay the same (`lens 50`) or change over the shot (`lens 50 -> 85`).

Check the timing without rendering:

```
bin/motionguide examples/perfume.shots --plan
```

Look at one frame:

```
bin/motionguide examples/perfume.shots --frame 120 frame.ppm
```

## Tips

- Gray shapes are placeholders. Keep them roughly the size of the real thing, so Muse gets the scale right.
- The checker floor is there on purpose. It makes every camera move easy to read.
- One idea per shot. Short shots of 2 to 5 seconds cut best.
- Plan 30 seconds for a full Muse Video 2 take.
- Change the plan as often as you want. It costs nothing.
