# Calibrated travel for Security+ 2.0

Experimental, based on v1691. Only timed openers without an encoder can use this option. The stock build keeps linear timing. No measurements or calibration values are included for a real door.

## Measure the opening

Measure vertical clearance from the floor to the bottom seal. Set 100% to the maximum usable clearance at full open. For each direction, record a continuous run from one end to the other with the camera fixed and a scale beside the door. Keep equipment out of the door path. Use original capture timestamps and account for any slow-motion playback.

For each frame of interest, divide the elapsed time by the duration of that run and the clearance by the full clearance. Use the same timing reference throughout. Record the first and last positions once each. Choose more points where speed changes and check interpolation against the remaining frames. Keep the existing full opening and closing duration settings accurate.

## Build locally

The stock board YAML fetches upstream code. To use this checkout, run these commands from the repository root with ESPHome 2026.11.1 installed. The CI helper rewrites only the copies in the scratch directory.

```sh
mkdir -p .esphome/local
cp ./*.yaml .esphome/local/
ln -sfn ../../components .esphome/local/components
GITHUB_ACTIONS=true GITHUB_WORKSPACE="$PWD/.esphome/local" python scripts/update_refs_for_ci.py
```

Save the following as `.esphome/local/profile.yaml`. These synthetic points illustrate a slow start and a slow finish. Use them for compilation tests only.

```yaml
packages:
  - !include v32disco.yaml
ratgdo:
  travel_profile:
    opening:
      stop_lead: 120ms
      points:
        - {time: 0%, position: 0%}
        - {time: 25%, position: 10%}
        - {time: 100%, position: 100%}
    closing:
      points:
        - {time: 0%, position: 100%}
        - {time: 80%, position: 10%}
        - {time: 100%, position: 0%}
```

```sh
esphome config .esphome/local/profile.yaml
esphome compile .esphome/local/profile.yaml
```

Both curves require 2 to 64 points. Time increases from 0% to 100%. Position increases when opening and decreases when closing. Adjacent points must differ on both axes. Omit `travel_profile` to restore stock behaviour.

## Correct a repeatable shortfall from closed

When partial openings consistently stop short, compare the curve time at the requested height with the curve time at the measured height. Use the difference as an estimate of the extra command time needed. Check several heights from fully closed. Leave the full travel duration unchanged.

Set `opening_start_delay` under `travel_profile` alongside `opening` and `closing`. It defaults to zero and accepts up to 5 seconds. It extends the STOP timer only for partial openings from a reported CLOSED state. Full opening, closing and restarts from intermediate positions retain their original timers.

With the correction enabled, a STOPPED report within one second of the scheduled STOP uses the actual interval between command dispatches minus the delay to estimate final clearance. Set the opening stop lead to zero when fitting this net correction from tape readings. Movement updates, earlier manual stops and late replies still use the motion report clock. The resulting position is an estimate, even when it matches the requested percentage.

## What to verify before relying on a profile

- The stop timer uses the difference between the two positions' time coordinates, scaled by the full duration for that direction. The position estimate uses the inverse calculation from the motion state report. Full open and full close still use the opener's normal commands.
- Command dispatch and the first motion report can occur at different times. Start with `stop_lead` omitted (zero). Measure partial stops from each endpoint. If the door consistently travels too far, a positive lead sends STOP earlier. The estimate still uses elapsed time until the opener reports a stop. Check the final physical gap separately.
- After boot, partial targets require an open or closed state as a reference. The controller skips moves whose calculated stop time is below 1 ms. It also skips partial closes with a nonzero closing delay and partial moves while a delayed close is pending.
- A restart midway through travel assumes the door resumes the full-run curve at its current height. Compare a recorded restart with the uninterrupted run at the same height. Extra acceleration on restart can cause errors that accumulate over several partial moves. Reaching an endpoint resets the estimate.
- These are timing estimates. Confirm actual clearance independently. Hardware behaviour, including stop, reversal and obstruction handling, needs supervised verification before deployment.
