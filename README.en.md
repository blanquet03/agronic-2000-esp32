# Controlling an Agrónic 2000 irrigation controller with an ESP32

*[Español](README.md)*

How to remotely start and stop a diesel irrigation engine with an ESP32 **without replacing** the Agrónic 2000
controller (Progrés) or opening it: the ESP32 only closes its digital inputs, as a dry contact would, and reads
the oil pressure switch.

This is not reverse engineering of the unit: it comes from the manual, measuring at the terminals and testing.

> ⚠️ **An engine that starts by itself can kill.** Lock out starting at the panel before working on it, keep the
> emergency stop and all protections, and never rely on the ESP32 for safety. This works in one particular
> installation; check yours. Use at your own risk.

## The idea

**The Agrónic is in charge; the ESP32 only presses its inputs.** Cranking, retries and oil protection stay in
the Agrónic. No two systems fight over the same engine, and if the ESP32 fails, everything works as before.

## Inputs used

| Input | Agrónic function | Purpose | ESP32 |
|---|---|---|---|
| E1 | IP, program start | Start | Output, GPIO25 |
| E2 | AT, temporary fault | Stop | Output, GPIO27 |
| E5 | PA, oil pressure switch | Is it running? | Input, GPIO26 |

Input numbers are from this installation: functions are assigned in the Agrónic settings.

## Wiring

Everything is isolated with PC817 optocouplers. **Do not join** the ESP32 and Agrónic grounds.

```text
START AND STOP (one of these for each)

 GPIO25 / GPIO27 --[R]--+            +-- collector --- input + terminal (E1 / E2)
                        | PC817 LED  |
 ESP32 GND -------------+            +-- emitter ----- input - terminal


PRESSURE SWITCH (in parallel, without breaking the loop)

 loop + --[ 47 kOhm ]---+            +-- collector --- GPIO26 (INPUT_PULLUP)
                        | PC817 LED  |
 loop - ----------------+            +-- emitter ----- ESP32 GND

 LOW = engine running (in this installation)
```

- **The drawing comes from our notes and its polarity has not been verified** against the real wiring.
- The PC817 transistor is polarised: find the positive input terminal with a multimeter first.
- Many PC817 modules already include the LED resistor. If yours does not, size it for 3.3 V.

## What took us time to find out

1. **Starting needs a pulse longer than 60 s.** With the IP input, the program only starts if it is active *at
   the moment the clock changes minute*. A short pulse works only sometimes. 70 s always covers a minute change.
2. **Stopping is immediate.** 5 s on the AT input is enough, as long as its detection delay is shorter. It stops
   the running program no matter who started it. In a *sequence*, though, it only stops the current step and the
   next one starts (Agrónic 2000 manual, p. 18).
3. **Reading the pressure switch must not load the line.** With a 3.3 kΩ resistor the 24 V loop dropped to
   7.5 V, the Agrónic no longer saw the switch and the engine would not start. **47 kΩ** works. The LED gets
   little current (about 0.5 mA), but enough for the ESP32 internal pull-up.
4. **Better not to use GPIO14 for starting.** Some people have seen pulses on it while the ESP32 boots. We have not
   measured it, but it is not worth the risk on a start signal. This example uses GPIO25.
5. **The program's irrigation time is your safety net.** If the ESP32 never sends the stop, the Agrónic stops
   the engine when that time is up. Do not set it longer than needed.
6. **Power:** on a laptop USB port the ESP32 kept rebooting from voltage drops. Use a stable 2 A supply.

## The program

[`src/main.cpp`](src/main.cpp) is a minimal PlatformIO example with no network or external services (comments
in Spanish and English, serial messages in Spanish). Use the serial port at 115200: `a` starts, `p` stops, `e` shows the state.

- Non-blocking pulses, never two at once; stop has priority.
- Checks every order against the pressure switch. If the engine has not stopped in 60 s, it repeats the stop once.
- Watchdog: if the program hangs, it reboots and the contacts open.

**Status:** the wiring and timings are proven in a real installation, which uses GPIO14 for starting. This
reduced example compiles but has not been tested on a board.

Test first **with the Agrónic inputs disconnected**, watching the optocoupler LEDs.

---

[MIT](LICENSE) license. Independent project, not affiliated with Progrés. Agrónic is a trademark of its owner.
