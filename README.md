# sunlightclock

Demo: https://clogwog.net/projects/panel-player/?project=sunlightclock

Sped-up day: https://clogwog.net/projects/panel-player/?project=sunlightclock&demo=1 (optional `&speed=N`, simulated minutes per real second)

A 32×32 RGB LED clock for a Raspberry Pi and the hzeller `rpi-rgb-led-matrix` library. The panel faces north over Melbourne. The sun rises on the right, arcs across the sky, and sets on the left behind the tree. The moon uses the same arc, with its lit side toward the sun.

![A day over Melbourne, 24 Nov 2026, with a real-time twinkle at 22:40](docs/day-cycle.gif)

The clip is that full day in 6-minute steps, so the star disc turns about 1.5° a frame, and when the sweep reaches 22:40 it holds for four real seconds at 12 frames a second. That is the latest time that night the Southern Cross is still in the open sky; by midnight it has passed behind the house. Twinkle and the birds advance with the playback gap of each frame, not with the frame number, so the hold flickers in place while the day sweep keeps turning.

The sky is driven by solar elevation, so dawn and dusk land on the real clock, not on fixed hours. Stars are one rigid disc around the south celestial pole, fixed at panel (22, 7) just under the clock. Radius is real polar distance, 90° + declination, at 0.50 pixels per degree, and the angle is right ascension against local sidereal time, so the Southern Cross, the Pointers and the field keep their shape and turn together. Seen looking toward that pole the turn is clockwise, one turn per sidereal day. The disc is larger than the panel, so stars sweep in from the edges, and the house, tree and ground cover any that pass behind them. They fade at dawn and dusk, twinkle between 70% and full brightness, and about a third of the field stars shift slightly in hue as they flicker. Clouds drift and birds flap through the day, and the house window lights when the sun is down. The time is HH:MM in a 3×5 font, top centre, with no blinking colon. Digit ink is the complement of the sky behind the glyphs, pulled lighter or darker when that complement would sit too close to the background, and capped by solar elevation so night and twilight stay soft.

The scenery study the picture was drawn from:

![Scenery study](docs/sheet.png)

## Build

`include/` and `lib/` are the same rpi-rgb-led-matrix sources the other clocks vendor. A fresh clone builds on the Pi (Adafruit RGB Matrix HAT):

```
make
sudo ./sunlightclock
```

`make` builds `lib/librgbmatrix.a` with `HARDWARE_DESC=adafruit-hat`, then the clock. The link line matches the other clocks: `-Iinclude`, `-DADAFRUIT_RGBMATRIX_HAT`, `-lrgbmatrix -lrt -lm -lpthread`.

An offline renderer does not need the library or a Pi. It writes PNG frames from the same drawing code:

```
make preview
./sunlightclock_preview --check
./sunlightclock_preview --date 2026-11-30 --time 13:08 --out noon.png --scale 8
./sunlightclock_preview --day 2026-11-24 --frames 72 --outdir frames
./sunlightclock_preview --gif 2026-11-24 --outdir frames --step-min 6 --hold 22:40 --hold-sec 4 --hold-fps 12
```

`tools/make_led_gif.py` writes `docs/day-cycle.gif` (round LEDs on black). It is 24 Nov 2026, one frame every 6 minutes, and at 22:40 the sweep holds for four real seconds at 12 frames a second. A full moon is up that night and travels from the right (east) to the left (west), the same arc as the sun.

## Run

```
sudo ./sunlightclock
sudo ./sunlightclock --led-brightness 40
sudo ./sunlightclock --demo
sudo ./sunlightclock --demo --demo-speed 30
sudo ./sunlightclock 120
```

| Flag | Meaning |
| --- | --- |
| `--led-brightness N` or `-b N` | Panel brightness, 1–100. Default 50, same idea as pacmanclock. Also accepts `--led-brightness=N`. |
| `--demo` | Play the current Melbourne date from midnight, then loop. The clock shows the simulated time. |
| `--demo-speed N` | Simulated minutes per real second. Default 60, so a day lasts 24 seconds. Also accepts `--demo-speed=N`. |
| `N` | Exit after N real seconds. |
| `--help` | Print the flags. |

The loop draws into a `FrameCanvas` and flips with `SwapOnVSync`. Hardware mapping is `adafruit-hat`, 32 rows, one chain, hardware pulsing disabled.

## Still frames

LED renders from the clock itself, not the scenery study:

| | | |
| --- | --- | --- |
| ![Night](docs/stills/night.png) | ![Dawn](docs/stills/dawn.png) | ![Sunrise](docs/stills/sunrise.png) |
| 22:00 night, Southern Cross | 05:35 first light | 05:52 sunrise |
| ![Noon](docs/stills/noon.png) | ![Afternoon](docs/stills/afternoon.png) | ![Sunset](docs/stills/sunset.png) |
| 13:08 noon | 18:40 afternoon | 20:10 sunset |
| ![Dusk](docs/stills/dusk.png) | ![Full moon](docs/stills/full-moon.png) | ![Quarter](docs/stills/quarter-moon.png) |
| 20:40 dusk | 23:00 full moon, 24 Nov | 20:30 quarter, 17 Nov |

A waning crescent (05 Dec, 04:30) is `docs/stills/crescent-moon.png`. Birds at 12:15 are `docs/stills/birds.png`. Three frames of the same night, two hours apart, show the disc turning: `docs/stills/night-2200.png`, `docs/stills/night-0000.png`, `docs/stills/night-0200.png`.

## How the sky is placed

- Place: latitude -37.81, longitude 144.96. Civil time is Australia/Melbourne, including the first-Sunday-in-October to first-Sunday-in-April daylight rule, computed from UTC. The Pi's zone setting is not used.
- Sun and moon position follow the compact solar/lunar formulas used by SunCalc (Meeus). Elevation sets the height on an east-to-west arc; azimuth sets the left/right place. Noon sits under the clock, sunrise on the right horizon, sunset into the tree.
- Sky colour is interpolated from solar elevation, with a morning palette and an evening palette, so the change is continuous.
- The moon is a disc whose bright limb points at the sun. Illuminated fraction is the phase.
- Stars are not placed on the sun's arc. They share one polar map around the south celestial pole at panel (22, 7): `x = 22 + r sin(HA)`, `y = 7 - r cos(HA)`, with `r = (90 + dec) * 0.50` and hour angle `HA = LST - RA`. Hour angle 0 is straight up from the pole and increasing hour angle is clockwise, which is the southern sky. Demo mode advances the same civil clock the sun uses, so the disc speeds up with it. The 22:00, 00:00 and 02:00 stills are one night, two hours apart.

Checked against published Melbourne values for 30 Nov 2026: solar noon elevation 73.7° near azimuth 0°, sunrise 05:52 near azimuth 118°, sunset 20:25 near azimuth 241°. A full moon on 24 Nov and a new moon on 9 Nov fall out of the same code.

## Notes

The sources stay in the C subset the browser player can interpret later: plain classes and functions, no virtuals of our own, no templates, no exceptions, and no pointer arithmetic. `sin`, `cos`, `sqrt`, `floor`, and `fmod` are the libm calls. `atan`, `asin`, and `acos` are local, because that player does not provide them. The 3×5 glyphs are tables drawn with `SetPixel`, same approach as pacmanclock's digits, because the face is the compact mockup font rather than a BDF.
