# Vectra movement playtest

Use VectraEditor Win64 Development on UE 5.7. Open Lvl_Vectra in a separate copy with the restored sources from #1. In Play settings choose two players and Play As Listen Server. Test as the joining player first, then swap roles. Use a flat run-up, a tall fixed wall, and a ledge with space above it. Do not save temporary geometry into the shared map.

## Controls and feel

- Hold forward and Left Shift (left stick click on gamepad). The first step should feel immediate. Speed rises from 450 to 680 cm/s in about 0.16 s after reaching run speed at full input. Backpedaling stays at run speed.
- Hold C or Left Ctrl (right stick click) at speed. A full sprint should enter a slide and widen the view. Release crouch to stand. At walking speed expect a crouch instead. Check low ceilings before standing.
- Compare a jump immediately after entering a fast boosted slide with one about a quarter second later. The first should give sprint-like carry. The second should travel farther. Keep crouch down through takeoff. A fresh entry boost needs two seconds. Try a downhill slope and an uphill return.
- To slide on landing, hold crouch before touching down with forward or lateral speed. A moving landing can slide below the normal 520 cm/s ground threshold if descending faster than 250 cm/s and moving at least 320 cm/s horizontally.
- Release jump after takeoff. Approach a tall, fixed wall within about 45 degrees of facing it. Release forward and press jump again as you reach the wall. A press up to 90 ms early can register. Strafe to shape the exit. Check that a second wall cannot launch you again before landing.
- To climb instead, keep pushing toward a ledge and hold jump. The lift and step-over need clear capsule paths. Try a 150 cm step and then a low ceiling above the same step. A blocked path should leave you outside.
- Check mouse and gamepad separately. Look input should remain direct. Only the local player's view should ease down and widen. Watch for camera clipping, unwanted roll or discomfort.

## Network checks

Enable `p.NetShowCorrections 1` on both players. Repeat the sequence under simulated delay, compare landing positions, and record any visible snaps with the move and frame rate. Restore normal settings after testing. Use an isolated session for network emulation.

## Initial evidence

Local development runs used Lvl_Vectra with temporary collision boxes and scripted character inputs. The 60 fps cap run carried about 939 cm/s on a timed slide jump. An early press at a 30 fps cap carried 680 cm/s. These are different input timings, not a frame-rate comparison. The rebound reversed the wall-normal velocity to 520 cm/s outward. A second airborne contact did not launch again. A 150 cm ledge allowed a climb, and the obstructed version did not. Both peers reached the same landing in the 50 ms per-side delay run. The probes were removed for the final build and connection check.

These are headless checks. Visual comfort, live input feel, uneven terrain, packet loss and the integration with the separate gameplay branch still need playtesting.

## Tuning references

The community [slide guide](https://apexmovement.tech/wiki/tech/General_Tech%3EFundamentals%3ESlide%3EFundamental_Slide_Tech_Article) and [wall rebound guide](https://apexmovement.tech/wiki/tech/General%20Tech%3EWall%20Tech%3EWallbounce%3EWallbounce%20article) informed the timing and approach controls. The speeds, input buffer and one-rebound limit are Vectra tuning choices.
