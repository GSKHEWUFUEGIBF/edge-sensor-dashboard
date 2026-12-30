# Edge Sensor Dashboard

Ten small sensor demos on one Arduino Nano 33 BLE Sense Rev2, and a laptop dashboard that shows them live.

![The dashboard says "Magnet detected" while a magnet is held near the board](Pictures/dashboard.png)

This is the demo video (1 min 32 s). The video and the picture replay real readings from our board.

https://github.com/user-attachments/assets/1fe831ba-c94e-48fd-a591-60e85b8dc0cb

The board reads its own sensor, compares the reading with a limit and decides. The laptop only shows what the board decided, so everything works with the Wi-Fi off.

## What works so far

Tested by hand on the board on 30 December 2026:

- **Working:** demos 1, 2, 3, 4, 6 and 8. Their readings are in the `Results` folder.
- **Not recorded yet:** demo 7.
- **Need a fix:** demo 5 mixes up the swipe directions, demo 9 can read far too low, and demo 11 can report a floor change while the board is still.

There is no demo 10. It was meant for humidity, and the humidity chip on our board is faulty. The details are at the end.

## What you need

- An Arduino Nano 33 BLE Sense **Rev2** and a USB cable
- Windows, with Edge or Chrome
- Arduino IDE 2, with the board package **Arduino Mbed OS Nano Boards** and the libraries `Arduino_BMI270_BMM150`, `Arduino_APDS9960` and `Arduino_HS300x`
- Python 3 with two packages: `pip install pyserial pillow` (Pillow is only for saving screenshots)

## Run a demo

1. Plug in the board and close the Arduino Serial Monitor.
2. Double-click `Start_Dashboard.bat`.
3. Choose a demo on the left, or press **Next demo**. The first time, its sketch is compiled, which takes 1 to 2 minutes. After that, loading takes about 20 seconds.
4. Follow the **Test steps**. Each one ticks itself when the board has decided it.
5. After the last step, the readings (CSV) and a screenshot are saved in the `Results` folder. **Save results** saves at any other time.

Keep the dashboard window visible while you test, because a hidden window cannot be photographed.

To upload from the Arduino IDE instead, press **Release port** first and **Connect again** afterwards. If you edit a sketch, choosing its demo compiles it again.

## Hands-on tests

Keep the board still while the screen says **Learning normal**.

| No. | Demo | Sensor | Do this | The screen should say |
|---|---|---|---|---|
| 1 | Pole Tilt Alarm | BMI270 accelerometer | Tilt it more than 15° and hold for over 1 second, then lay it flat | Tilted, then Upright |
| 2 | Valve Position Tracker | BMI270 gyroscope | Keep it flat, turn it 45°, then 90°, then back | Partly open, Open, Closed |
| 3 | Meter Magnet Tamper Alarm | BMM150 magnetometer | Bring a small magnet close, then remove it | Magnet detected, then Normal about 1 second later |
| 4 | Touch-Free Switch | APDS-9960 proximity | Bring a hand close and take it away, twice | Lamp on, then Lamp off |
| 5 | Touchless Appliance Control | APDS-9960 gesture | Swipe away from you, towards you, left and right, a few cm above the chip | Light on, Fan on, Socket on, All off |
| 6 | Automatic Street Light | APDS-9960 ambient light | Cover the chip for 2 seconds, then uncover it | Night, then Day |
| 7 | Wire Colour Identifier | APDS-9960 colour | Hold white paper 1 cm above and press **Learn white**. Then try red, yellow, green and blue | The colour's name |
| 8 | Clap Switch | MP34DT06JTR microphone | Clap once, talk normally, then clap again | Lamp on, no change, Lamp off |
| 9 | Panel Overheating Alert | HS3003, or LPS22HB as backup | Hold a warm, dry finger on the chip, then let go | Getting warm, perhaps Too hot, then Normal |
| 11 | Lift Floor-Change Detector | LPS22HB pressure | Carry the board and laptop up one floor, then return | Above start, then Same floor |

If a gesture shows the wrong direction, turn the board around and try again. If a colour is wrong, hold that sample over the chip and press its Teach button.

## Files

- `D01` to `D11`: one short sketch for each demo. Each prints lines such as `D01,tilt_deg=3.2,limit=15,state=UPRIGHT`.
- `dashboard.py`: reads those lines over USB, loads the demos and saves the results.
- `dashboard.html`: the screen.
- `Demo_Video.mp4`: the demo video, to download.

## How the screen was designed

- **Calm when normal.** Strong colour appears only for a warning (amber) or an alarm (red), so a problem is noticed at once. Control rooms use this idea, called high-performance HMI.
- **Colour is never the only sign.** Every state also has an icon and a word.
- **One main number, on its own scale.** The scale shows the same limits as the sketch.
- **The strip under the graph shows the board's decision** at each moment, next to the reading that caused it.
- **Old readings turn grey** if the board stops sending, so they are not mistaken for live ones.
- **The red, green and blue lines were tested** for colour-blind viewers.
- **It works with no internet.** Turn off Wi-Fi during the demo to show that every decision is made at the edge.

## Why there is no demo 10

The temperature and humidity chip (HS3003) on our board answers, but every reading is stuck at its maximum (100 %RH, 125 °C). Unplugging the board did not help, so the chip is probably faulty. That is why the humidity demo is left out, and demo 9 uses the temperature sensor inside the LPS22HB pressure chip.
