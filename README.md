# Digital Sunflower

Autonomous solar tracking system built with an Arduino Uno. It reads four light sensors, works out where the sun is, and turns a solar panel to face it all day. At night the panel goes back to the east and waits for sunrise, like a real sunflower.

Embedded Systems Lab project, Hacettepe University, 2025.

## How it works

Four light sensors (LDRs) sit around a cross-shaped divider on the panel. When the panel faces the sun, all four get the same light. When it is off target, the divider shades some of them.

```text
  top left   |  top right
-------------+-------------    seen from behind the panel,
 bottom left | bottom right    looking at the sun
```

Every 40 ms the sketch:

1. **Reads the sensors.** It averages 16 samples per LDR and converts them to conductance, so the sensors stay comparable in both weak light and direct sun.
2. **Computes the angles.** For each axis it compares the light on the two sides, `(a - b) / (a + b)`, and turns the result into a step of up to 1.5°, within the range of the mount.
3. **Drives the servos.** An axis starts turning when the difference passes 0.15 and stops below 0.03. In between, the servos rest, which avoids jitter and saves power.

After one minute of darkness the panel moves to its night position. Short shadows are ignored.

## Parts

| Part | Quantity |
|---|---|
| Arduino Uno | 1 |
| LDR | 4 |
| 10 kΩ resistor | 4 |
| Servo motor (SG90 for a small panel, MG996R for a heavier one) | 2 |
| Pan-tilt mount with a solar panel | 1 |
| Cross-shaped divider, about 4 cm tall | 1 |
| 5 V supply for the servos | 1 |

For outdoor use, 1 kΩ resistors give finer readings in direct sun. Set `LDR_RESISTOR` to the value you use.

## Wiring

| Part | Arduino pin |
|---|---|
| LDR top left | A0 |
| LDR top right | A1 |
| LDR bottom left | A2 |
| LDR bottom right | A3 |
| Pan servo signal (left-right) | 9 |
| Tilt servo signal (up-down) | 10 |

Each LDR is wired as a voltage divider:

```text
5V ---[ LDR ]---+---[ 10 kΩ ]--- GND
                |
           analog pin
```

Power the servos from the separate 5 V supply, not from the Arduino's 5V pin: they can draw enough current to reset the board. Connect the supply's GND to the Arduino's GND.

## Upload

1. Open `DigitalSunflower.ino` in the Arduino IDE.
2. Select **Arduino Uno** as the board and upload. The only library it needs, Servo, comes with the IDE.
3. Open the Serial Monitor at 9600 baud. Each line shows the light on the four LDRs, the two angles, and whether night mode is on:

```text
TL:9890 TR:11278 BL:8756 BR:10470 pan:75 tilt:44 night:0
```

## Calibration

The settings are constants at the top of the sketch.

1. **Range.** Set `PAN_MIN`, `PAN_MAX`, `TILT_MIN` and `TILT_MAX` to angles your mount can reach without straining the servos.
2. **Direction.** Shine a flashlight from the left, then from above. If the panel turns away from the light, change `PAN_DIRECTION` or `TILT_DIRECTION` to `-1`.
3. **Sensors.** In daylight, cover the LDRs with a sheet of white paper so they all get the same light. Left and right, and top and bottom, should read within about 20 % of each other. If not, swap the LDRs around or replace the odd one.
4. **Night.** Check the readings at dusk and set `NIGHT_LEVEL` to the level at which the tracker should go to sleep. Keep `DAY_LEVEL` higher.
5. **Position.** Place the base so that the panel faces south when the pan servo is at 90° (northern hemisphere).

For a single-axis tracker with two LDRs and one servo, set `DUAL_AXIS` to `false` and connect only A0, A1 and pin 9.
