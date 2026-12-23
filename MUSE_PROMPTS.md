# Muse Video 2 prompts that use the guide

Upload `guide.mp4` as the video reference and 1 to 3 look stills as image references. Then use this structure. Keep the block names and the order.

```markdown
FORMAT: [30] seconds, 16:9, [8] shots with hard cuts, cinematic commercial.

REFERENCES: The video reference sets the camera, the lenses, the timing and every cut. Follow it exactly. Its gray shapes are only placeholders for the real objects. The image references set the look, the product and the place.

PRODUCT: [a frosted glass perfume bottle with a brass cap and a cream label].

PLACE: [a stone plinth in a sunlit courtyard, warm limestone wall, one pillar on the right].

SHOTS:
- 0.0 to 4.0 s: [wide, slow push-in, the courtyard in late sun]
- 4.0 to 9.0 s: [orbit around the bottle, 50 mm]
- [one line per shot, with the same times as plan.txt]

SOUND: [soft wind, a distant fountain, no music, no voice].

PICTURE: [35 mm film, warm late sun, soft contrast, fine grain, shallow depth of field].
```

## Test first

Before the full take, make a 5-second test with sound on. Cut the hardest shot out of the guide and use it with one still:

```
ffmpeg -ss 9 -t 4 -i out/perfume/guide.mp4 test_shot.mp4
```

If Muse follows the camera, make the full 30-second take with the whole guide.

## Fix one shot

If one shot is weak, change only that shot in the `.shots` file, render again, cut that shot out of the new guide, make a short take for it and put it back with FFmpeg. You don't need to redo the whole film.
