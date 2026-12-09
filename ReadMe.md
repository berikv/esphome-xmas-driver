# ESPHome Xmas Driver

External ESPHome component for *bidirectional* LED strings driven through an H-bridge. It uses paired PWM channels with automatic deadband to keep forward/reverse phases separated, giving you smooth base brightness plus optional shimmer, spark, and loop effects tuned for slow-moving holiday lights.

## Features

- Purpose-built for bidirectional strings via an H-bridge (forward/reverse legs)
- Dual LEDC PWM outputs with automatic deadband to avoid shoot-through
- Base brightness control with optional shimmer dimming and clustered spark bursts
- Optional loop effect that crossfades the forward/reverse legs for a slow breathing pattern
- Works with ESP32 targets that expose LEDC (tested on ESP32-C6)

## Bidirectional wiring at a glance

```ascii
          ESP32                    H-Bridge                   LED String
       ------------        -----------------------         ----------------
       forward_pin  -----> | INA (A enable/input) | ---->  +/A lead
       reverse_pin  -----> | INB (B enable/input) | ---->  -/B lead
                 GND ----> | GND                  |
```

Forward/reverse pins drive the two sides of the bridge; the driver staggers PWM with a deadband so both halves are never high at the same instant.

## Quickstart

Clone (or submodule) this repo next to your ESPHome config and reference its `components` folder as an external component:

```yaml
external_components:
  - source: ../esphome-xmas-driver/components   # adjust to your path
    components: [xmas_driver]
```

When published to GitHub, you can point ESPHome at the repo root (it auto-discovers `components/`):

```yaml
external_components:
  - source: github://<user>/esphome-xmas-driver
    components: [xmas_driver]
```

Then configure the driver with two GPIOs wired to the forward/reverse inputs of your bridge:

```yaml
xmas_driver:
  id: driver
  forward_pin: D9
  reverse_pin: D10
```

Attach it to a `template` output or light to set brightness and tweak effects. Example using a monochromatic light:

```yaml
output:
  - platform: template
    id: xmas_light_output
    type: float
    write_action:
      - lambda: |-
          id(driver)->set_state(state);

light:
  - platform: monochromatic
    name: "Xmas Lights"
    output: xmas_light_output
    default_transition_length: 2s

script:
  - id: update_effects
    mode: restart
    then:
      - lambda: |-
          id(driver)->update_effects(loop_enabled, loop_speed, shimmer, sparks, shimmer_intensity);
```

The driver exposes:

- `set_state(float brightness)` to set the base level (0.0–1.0)
- `update_effects(bool loop, float loop_speed, bool shimmer, bool sparks, float shimmer_intensity)` to control built-in effects

## Notes

- PWM uses LEDC low-speed mode, 12-bit resolution at 100 Hz.
- The code clamps brightness and effect intensities to prevent over-driving either leg.
- If publishing, set the `external_components` `source` to your Git URL (e.g. `github://<user>/esphome-xmas-driver`).
