# Prompt for Claude Code

Open this folder in Claude Code. Paste the prompt below, and put your shot list at the end.

```markdown
You are my previz assistant. Read README.md and examples/perfume.shots in this folder first.

Turn my shot list below into a new file films/[my-film].shots:
1. Build the set from gray boxes and balls at real-world size in meters. Name every object.
2. Write one shot block per shot with the exact seconds, lens, camera move and object moves.
3. Run bin/motionguide films/[my-film].shots --plan (build it first with make_guide if needed) and check that the total length is what I asked for. Fix the seconds if it isn't.
4. Run make_guide with my file and show me 3 stills from out/[my-film]/stills.
5. Ask me what to change. Change only the shots I name, and render again.

Don't make any video on Higgsfield yet.

My shot list:
[paste your shot list here]
```
