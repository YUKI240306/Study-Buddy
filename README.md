# 👽 Study Buddy

A Pomodoro study robot with an alien face. It watches whether you sit at your desk and whether there is enough light, runs the focus timer only while you really study, and shows everything live on a Node-RED dashboard with statistics and tips.

**Course:** Computer Toolkit (YP0846), Thomas More, 2026
**Demo video:** https://drive.google.com/file/d/1k3k56fGTvrKZTUdfaZdpeTSmKNPPlkVp/view?usp=sharing

## Tier: 2

**Tier 1**
- [x] Clear creative concept: a study robot for students that keeps you focused at your desk with enough light
- [x] At least 2 sensors: ultrasonic distance (HC-SR04) and light (LDR)
- [x] Outputs that react to the sensor data: RGB LED, buzzer, OLED face, arm servo
- [x] Arduino sends data over serial (JSON, 4× per second)
- [x] Node-RED validates incoming messages with a regex; bad messages are dropped, not shown
- [x] Every sensor in real time with a gauge, plus a chart with the history
- [x] At least 2 live statistics: light and distance min / avg / max
- [x] Threshold alert on the dashboard: average turns red, "too dark" / "away" status
- [x] Raw light value (0–1023) next to % and volts, conversion explained below
- [x] Clean, commented Arduino code with functions, non-blocking with `millis()`

**Tier 2**
- [x] 3+ inputs: ultrasonic, LDR and a joystick (not used in class)
- [x] Two-way: Start / Pause / Stop buttons, focus time dropdown and two sliders change the Arduino
- [x] Adjustable thresholds from the dashboard: desk distance and darkness threshold
- [x] Richer statistics: number of threshold events (times you left, times it got dark), time spent above a threshold (time away, % of time too dark), focus score, history of the last sessions, with a reset button
- [x] 2 dashboard pages: *Mission control* (live + controls + settings) and *Mission report* (statistics)
- [x] Own HTML/CSS in template nodes: alien space theme and a custom statistics card

---

## What it does

- **Focus timer** with 4 options: 1 min (test), 15, 25 or 45 min. The break matches the focus time: 20 s, 5, 10 or 15 min.
- **Desk check (ultrasonic sensor):** if you leave the desk for more than 15 s, the timer pauses, the OLED says *COME BACK!*, the LED blinks blue and the head looks around for you.
- **Light check (LDR):** if it is too dark for more than 5 s, the OLED says *TOO DARK!*, the LED turns red and the head shakes "no".
- **Alien face on the OLED:** blinks, looks around, smiles during the break.
- **Arm servo** waves at the start, at the end of the focus time and after the break.
- **Joystick:** up/down = choose the time, short press = start / pause / skip break, hold 2 s = stop.
- **Node-RED dashboard** with two pages:
  - *Mission control*: live light and distance, timer and state, Start / Pause / Stop, focus time, adjustable thresholds.
  - *Mission report*: statistics per session and for all sessions, live tips, history of the last 5 sessions.

## Inspiration and my own additions

The basic idea (a Pomodoro helper that checks if you are at your desk) is close to one of the inspiration examples given in the assignment. I noticed this late, so here is what I added myself:

- an alien character with an animated OLED face (blinking, searching, happy eyes)
- two servos: a waving arm and a head that searches for you or shakes "no"
- a light sensor with a "too dark" warning and an adjustable threshold
- the timer only counts time when you are really at the desk
- breaks that depend on the chosen focus time
- two-way control: the joystick and the dashboard stay in sync
- regex validation of all messages in both directions
- per-session statistics with a focus score, time away, history and live tips
- a custom "alien mission control" theme for the dashboard

---

## Hardware

| Part | Amount |
|---|---|
| Arduino Uno (Elegoo) | 1 |
| Ultrasonic sensor HC-SR04 | 1 |
| Photoresistor (LDR) + 10 kΩ resistor | 1 + 1 |
| Joystick module (VRx, VRy, SW) | 1 |
| RGB LED, common cathode + 220 Ω resistors | 1 + 3 |
| Active buzzer | 1 |
| OLED display SSD1306 128×64, I2C | 1 |
| Micro servo SG90 (arm + neck) | 2 |
| Capacitor 470 µF (servo power) | 1 |
| Breadboard + jumper wires | |

## 3D model

![Study Buddy 3D model](3d-model/StudyBuddy_3D.png)

Before building the case I made a 3D model to plan the sizes (base 150×130×60 mm, torso 75×80×70 mm, head 45×35×40 mm).
- [`StudyBuddy_3D.stl`](3d-model/StudyBuddy_3D.stl): GitHub shows it as an interactive 3D view (rotate and zoom)
- [`StudyBuddy_3D.obj`](3d-model/StudyBuddy_3D.obj) + `.mtl`: with colours, opens in Blender (File > Import > Wavefront OBJ)

## Wiring

| Component | Pin on component | Arduino |
|---|---|---|
| HC-SR04 | Trig / Echo | D9 / D10 |
| LDR + 10 kΩ (voltage divider) | middle point | A0 |
| Joystick (glued in turned 90°, so the axes are swapped) | VRy / VRx / SW | A1 / A2 / D2 |
| RGB LED (via 220 Ω) | R / G / B | D6 / D5 / D3 |
| RGB LED | common cathode | GND |
| Buzzer | + / − | D4 / GND |
| Servo arm | signal | D7 |
| Servo neck | signal | D8 |
| OLED | SDA / SCL | A4 / A5 |
| OLED | VCC / GND | 5V / GND |

The servos get 5V and GND from their own rail on the breadboard with a 470 µF capacitor (stripe to −) to smooth the current peaks.

```mermaid
flowchart LR
  subgraph Inputs
    S[HC-SR04<br/>distance]
    L[LDR<br/>light]
    J[Joystick]
  end
  subgraph Outputs
    O[OLED face]
    R[RGB LED]
    B[Buzzer]
    A[Arm servo]
    N[Neck servo]
  end
  S --> U((Arduino Uno))
  L --> U
  J --> U
  U --> O
  U --> R
  U --> B
  U --> A
  U --> N
  U <-->|USB serial 115200| NR[Node-RED<br/>dashboard]
```

---

## Repository

| Folder / file | What it is |
|---|---|
| `StudyBuddy/StudyBuddy.ino` | the Arduino code (final version v7) |
| `ServoTest/ServoTest.ino` | small test sketch for the two servos |
| `Node-Red/flows.json` | the Node-RED flow with the dashboard |

## How the Arduino code works

- **Non-blocking:** everything uses `millis()` instead of `delay()`, so the timer, buzzer, servos, OLED and serial work at the same time.
- **State machine:** `IDLE` → `FOCUS` (with a `paused` flag) → `BREAK_TIME` → `IDLE`.
- **Functions:** every output has a start function and an update function (`beep` / `updateBuzzer`, `waveArm` / `updateArm`, `shakeHead` / `updateHead`), plus `drawFace` for the OLED and `handleCommand` for Node-RED commands.
- **Raw values to units:**
  - distance = echo time × 0.034 / 2 (cm)
  - light: 10-bit ADC gives 0–1023 for 0–5 V → volts = raw × 5 / 1023, percent = raw / 1023 × 100

---

## Communication

USB serial, **115200 baud**, every message ends with a newline (`\n`).

### Arduino → Node-RED (JSON, 4× per second)

```json
{"mode":"FOCUS","left":874,"focusMin":15,"opt":1,"dist":53,"light":760,"away":0,"dark":0,"desk":90,"darkTh":600}
```

| Field | Meaning | Unit / range |
|---|---|---|
| `mode` | IDLE, FOCUS, PAUSE or BREAK | text |
| `left` | time left | seconds |
| `focusMin` | chosen focus time | minutes |
| `opt` | chosen option | 0–3 |
| `dist` | distance to you | cm |
| `light` | raw light value | 0–1023 |
| `away` | you are away from the desk | 0 / 1 |
| `dark` | it is too dark | 0 / 1 |
| `desk` | "at the desk" threshold | cm |
| `darkTh` | darkness threshold | 0–1023 |

### Node-RED → Arduino (text commands)

| Command | Action | Checked on the Arduino |
|---|---|---|
| `START` | start focus | only in IDLE |
| `PAUSE` | pause / continue | only in FOCUS |
| `STOP` | stop focus or skip the break | FOCUS or BREAK |
| `TIME:0` … `TIME:3` | 1 / 15 / 25 / 45 min | 0–3, only in IDLE |
| `DESK:<cm>` | desk threshold | 10–300 |
| `DARK:<value>` | darkness threshold | 0–1023 |

### Validation

- **Incoming:** the `validate` node checks every line with a regex before JSON parsing (field order, allowed words, number of digits). Bad lines are dropped, counted and shown as a warning. This also catches the broken first line that arrives when the Arduino resets.
- **Outgoing:** the `check command` node only lets the six command types through (`^(START|PAUSE|STOP|TIME:[0-3]|DESK:\d{2,3}|DARK:\d{1,4})$`).
- The Arduino checks the value ranges again, so there is a double check: regex for the format, Arduino for the limits.
- Two inject nodes (`test bad input`, `test bad command`) show this live.

---

## Dashboard and statistics

- **Gauges** for light and distance, and a **chart** with the light history, with deadband filters (only update on a change of 15 for light or 3 cm for distance), plus light in % and volts.
- **Controls:** Start / Pause / Stop, focus time dropdown, sliders for the desk distance and the darkness threshold. The sliders and dropdown show the real values from the Arduino.
- **Statistics (Mission report):**
  - this session: focus score (time at the desk / total focus time), time left, time away, times you left, times it got dark, % of time too dark, light and distance min / avg / max (avg turns red when worse than the threshold)
  - all sessions: finished sessions, total study time, average focus score, table of the last 5 sessions
  - tips: live advice during focus, a self-care tip during the break, a summary after the session
  - a manual pause does not lower the focus score
  - statistics are saved to disk, so they survive a Node-RED restart
- **Own HTML/CSS:** a custom theme (space background, glass cards, alien green) in a `style` template, and a fully custom HTML statistics card.

---

## How to run

1. Wire everything as in the table above and upload `StudyBuddy/StudyBuddy.ino` with the Arduino IDE.
   Libraries: **Adafruit SSD1306**, **Adafruit GFX**, **Servo**.
2. Install **Node.js 24 LTS** and Node-RED (`npm install -g --unsafe-perm node-red`).
3. In Node-RED install the palettes **node-red-dashboard** and **node-red-node-serialport**.
4. Import `Node-Red/flows.json` and set the serial port to your COM port (115200 baud).
5. Optional, to keep the statistics after a restart: in `~/.node-red/settings.js` enable
   ```js
   contextStorage: { default: { module: "localfilesystem" } },
   ```
6. Close the Arduino Serial Monitor, start Node-RED and open `http://127.0.0.1:1880/ui`.

---

## Reflection

**What went well**
- The non-blocking code with `millis()`: the timer, sensors, servos, buzzer and OLED all work at the same time.
- Two-way communication: the joystick and the dashboard control the same robot and stay in sync.
- The statistics page with a focus score, time away, tips and a history of the last sessions.
- The case: I designed it with drawings and a 3D model first and then built it from black foam board, with the sonar as the "eyes", the OLED in the head and the light sensor as an antenna.

**Problems and what I learned**
- I used a 10 Ω resistor instead of 10 kΩ for the LDR, so the values made no sense. Lesson: check the colour bands.
- The joystick VRy and SW wires were swapped, so the button did not work.
- The buzzer was connected the wrong way round (polarity), and later a loose LED wire made the colour flicker.
- The dashboard was very laggy: data arrived in bursts of about 4 seconds. The Arduino Serial Monitor was smooth, so the problem was Node.js 26. Going back to Node.js 24 LTS fixed it.
- The baud rate has to be the same on both sides (Arduino and Node-RED); `delay()` is not the same thing as baud.
- Node-RED and the Arduino IDE cannot use the COM port at the same time: stop Node-RED before uploading.
- Building the case caused new problems: wires came loose, the joystick was glued in turned 90° (I swapped the VRx/VRy wires and flipped the direction in the code), and the arm only swung to the side. The arm sits on the right side, so I mirrored the servo angles (170 = down, 5-40 = up) and mounted the arm again in the rest position. Lesson: test every part again after moving it into the case.
- The neck servo stopped working during the final build. I tested it with `ServoTest.ino` and checked the wires, but it did not move, so the servo itself is broken. The head code (looking around when you are away, shaking "no" when it is too dark) is still in the project and would work with a new SG90.
- I started using git late, so I rebuilt the commit history from my saved versions (v1–v7) on the same day instead of committing step by step. One commit (ServoTest) was empty by mistake and fixed in the next commit. Next time I will commit from the start.

**What I would do next**
- Replace the broken neck servo.
- Save statistics per day and show a weekly overview.
- Hide the wires better and make the case stronger (screws instead of hot glue).

---

## Use of AI

I used **Claude (Anthropic)** as a learning and debugging assistant during this project:
- explaining concepts (millis, state machines, regex, 10-bit ADC, Node-RED nodes)
- help with debugging (wiring problems, serial lag, Node.js version, git)
- suggestions for code, the statistics function and the dashboard CSS
- help with structuring this README
- adding English subtitles to my demo video
- generating the 3D model files from my case sizes

I built and wired the hardware myself, tested every step, chose the features and the design, and I can explain and change all of the code.

## Sources

- Arduino reference: https://docs.arduino.cc/language-reference/
- Adafruit SSD1306 / GFX libraries: https://github.com/adafruit/Adafruit_SSD1306
- Node-RED documentation: https://nodered.org/docs/
- node-red-dashboard: https://github.com/node-red/node-red-dashboard
- Course materials Computer Toolkit (Thomas More)
