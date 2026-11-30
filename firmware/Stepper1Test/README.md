# Stepper 1 Serial Monitor test

Hardware: classic Nano on the MR Innovative board, first A4988 socket / CN1 (STP1). **No automatic motion.** This is a motor-only sketch; it replaces the running servo sketch while loaded, does not operate the TFT or cutter servos, and does not write EEPROM.

## Before powering the motor

- Isolate the feeding mechanism for initial free-shaft testing. This sketch has no limit-switch input, stall detection, encoder feedback or automatic travel limits. Position is only an issued pulse count.
- Remove 12V and USB before wiring or unplugging motors. Do not hot-plug an A4988 or motor.
- Confirm STEP=A1, DIR=A0, and Nano D12 reaches the carrier ENABLE through the physical PCB EN link. ENABLE is shared by both A4988 sockets. Leave the unused second motor disconnected while all power is removed; enabling this sketch energizes both drivers if linked.
- Confirm appropriate motor current limit, carrier orientation, VMOT/VDD, RESET/SLEEP and microstep settings. Check local VMOT bulk decoupling.
- Resolve the PCB schematic's STEP pull-downs marked 200 ohms before running. Those would load a HIGH Nano output by about 25mA if actually fitted. Confirm actual resistor population rather than assuming the drawing matches the PCB.
- Verify a suitable hardware ENABLE pull-up to its own VDD so the drivers remain disabled during reset/bootloader operation. The sketch can only control enable after setup begins.

## Pins

| Function | Nano |
|---|---|
| First A4988 DIR | A0 |
| First A4988 STEP | A1 |
| Shared A4988 ENABLE (active LOW) | D12, via EN link |
| Second A4988 STEP | A3, held LOW |
| L298N enables | D9, held LOW |
| L298N inputs | D7/D8/D10/D11, held LOW |

No TFT level conversion is needed for the A4988 with 5V VDD. Motors connect only to the A4988 output connector; neither STEP nor DIR supplies motor current.

## Upload

1. Keep 12V motor power off. Open `Stepper1Test/Stepper1Test.ino` in Arduino IDE.
2. Select **Arduino Nano**, **ATmega328P** and its USB port. Use **Old Bootloader** only if required by the installed Nano. No extra libraries are required.
3. Upload, then open Serial Monitor at **115200 baud**, **Newline**.
4. Confirm `DISABLED IDLE`. Safely restore the verified supply arrangement for powered testing; avoid tying an external 5V output to USB power without checking the Nano's power path.

## First test (send each line separately)

```text
status
rate 50
enable
f 20
r 20
disable
```

`enable` may cause a small alignment movement as the coils energize. It sends no STEP pulses. Forward is arbitrary; if it is opposite the desired feed direction, change `FORWARD_LEVEL` or use reverse for testing. Do not rearrange wires while powered.

Then, if movement is smooth, try `enable`, `f 100`, `r 100`, then `disable`. Increase rate cautiously only after initial tests succeed.

| Command | Effect |
|---|---|
| `enable` | Enable shared A4988 outputs; no commanded travel |
| `f` / `r` | One STEP pulse forward/reverse |
| `f 100` / `r 100` | Finite move, 1–10000 pulses |
| `rate 100` | 20–500 STEP pulses/second; change only when idle |
| `stop` / `disable` | Cancel travel and remove holding torque from both A4988s |
| `status` / `help` | State or command list |

Default rate is 100 pulses/second; pulse target width is 20 microseconds. Microstep jumpers determine travel per pulse. For a 200-full-step/revolution motor, pulses/revolution are 200 × the configured microstep factor. This sketch does not assume a motor step angle, microstep setting or feed distance.

After a completed move the motor stays energized/holding until `disable` or `stop`. `stop` is a software command requiring a line ending, not a hardware emergency stop or brake. Disconnect motor power for unexpected movement or a stall; keep clear of the mechanism. Serial output can slow pulse servicing; the scheduler does not issue catch-up bursts.

## Acceptance / report back

- No commanded motion on startup; enable state is confirmed at the physical driver.
- Smooth finite forward/reverse movement, opposite directions, and return close to the starting point after equal pulse counts.
- No continuous buzzing without rotation, resets, excessive heating or missed motion. Inspect holding current/temperature without touching live conductors.
- STOP interrupts a longer move and removes holding torque.
- Report motor model, current-limit setting, microstep factor, working rate and forward direction before adding the feed mechanism.

Validation: the sketch's command/motion state machine was compiled and exercised with a host-side Arduino API stub. Checks covered exact forward/reverse pulse counts, disabled startup, invalid commands/ranges, stop during a pulse, and no second-driver step pulses. **Not compiled against the AVR core or tested on the physical motor in this environment.** Hardware behavior remains to be verified.
