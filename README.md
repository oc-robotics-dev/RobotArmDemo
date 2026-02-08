# Robot Arm Demo
OC Robotics Arm Demo and Testing Code in Arduino IDE.

## Overview

Written by Co-Pilot for Arduino RP2040-Zero.
Firmware for an RP2040 controller that maps a two-axis analog joystick to two H-bridge driven motors (Motor 1 and Motor 2) and provides a dedicated Motor 3 with homing and button control.

### Key behaviors

- **Motor 1 and Motor 2**: Joystick X and Y map directly to Motor 1 and Motor 2 respectively. Each axis commands full forward, stop, or full reverse immediately (no speed scaling). Use the `M1_FLIP_PINS` and `M2_FLIP_PINS` flags to invert motor wiring in software if a direction is reversed.
- **Motor 3**: On startup Motor 3 runs a 15 second homing routine (flipped direction). After homing, hold the Motor 3 button to run Motor 3 forward; on release the firmware waits 3 seconds then drives Motor 3 in reverse and holds it reversed until the button is pressed again.
- **Status LEDs**: A single NeoPixel and the onboard heartbeat LED indicate system state. The NeoPixel blinks purple when Motor 1 and Motor 2 are idle and the Motor 3 button is not pressed; it turns green while motors are actively driven or while the Motor 3 button is pressed.
- **Safety and wiring**: Direction pins are set before PWM to avoid braking artifacts. Ensure the motor power supply ground is common with the RP2040 ground and that any H-bridge enable/fault pins are handled externally.

### How to use

1. Wire the H-bridge inputs, joystick, button, NeoPixel, and heartbeat LED to the pins listed in `Pinout.md`.  
2. Confirm common ground between motor supply and RP2040.  
3. Open the sketch in the Arduino IDE, adjust `M1_FLIP_PINS`, `M2_FLIP_PINS`, `JOYSTICK_INVERT_X`, and `JOYSTICK_INVERT_Y` if needed, then upload.  
4. On power-up Motor 3 will run its 15 second homing routine. After homing, use the joystick to control Motor 1 and Motor 2; hold the Motor 3 button to run Motor 3 forward, release to trigger the 3 second wait and then reverse hold.

### Troubleshooting

- If a motor spins the wrong way, toggle the corresponding `M?_FLIP_PINS` flag and re-upload.  
- If a joystick direction seems underpowered, verify common ground and H-bridge wiring; try swapping the motor to another channel to isolate motor vs driver issues.  
- If the NeoPixel does not show the expected colors, check NeoPixel data wiring and power; the onboard heartbeat LED should still blink if the MCU is running.


# Pinout

This file documents the MCU pins used by the RP2040 firmware and their purpose.

M1_IN1  : GPIO 5   - Motor 1 direction A - H-bridge IN1 for Motor 1 direction control  
M1_IN2  : GPIO 6   - Motor 1 direction B - H-bridge IN2 for Motor 1 direction control  
M1_PWM  : GPIO 3   - Motor 1 PWM         - PWM drive for Motor 1 (full duty used)

M2_IN1  : GPIO 10  - Motor 2 direction A - H-bridge IN1 for Motor 2 direction control  
M2_IN2  : GPIO 11  - Motor 2 direction B - H-bridge IN2 for Motor 2 direction control  
M2_PWM  : GPIO 2   - Motor 2 PWM         - PWM drive for Motor 2 (full duty used)

M3_IN1  : GPIO 14  - Motor 3 direction A - Motor 3 direction pin (forward)  
M3_IN2  : GPIO 15  - Motor 3 direction B - Motor 3 direction pin (reverse)

JOY_X_PIN : ADC 26 - Joystick X axis    - Analog input; X axis maps directly to Motor 1 direction  
JOY_Y_PIN : ADC 27 - Joystick Y axis    - Analog input; Y axis maps directly to Motor 2 direction

BTN_M3_PIN : GPIO 28 - Motor 3 button   - Active LOW; hold to run Motor 3 forward

NEOPIXEL_PIN : GPIO 16 - NeoPixel data  - Single RGB NeoPixel for status (purple heartbeat / green active)  
HEARTBEAT_PIN : GPIO 25 - Heartbeat LED - Onboard hardware LED used for 1 s on / 1 s off heartbeat

# Configuration flags (edit at top of sketch)

M1_FLIP_PINS       - boolean to invert Motor 1 IN pin logic without rewiring  
M2_FLIP_PINS       - boolean to invert Motor 2 IN pin logic without rewiring  
JOYSTICK_INVERT_X  - boolean to invert joystick X polarity if needed  
JOYSTICK_INVERT_Y  - boolean to invert joystick Y polarity if needed

# Notes

- Each motor uses two direction pins (IN1/IN2) and a PWM pin; direction pins are set before PWM to avoid braking artifacts.  
- Motor3 is driven by direction pins only in this design; it does not use a dedicated PWM pin.  
- Ensure motor supply ground is common with the RP2040 ground.  
- Adjust the boolean flags above and re-upload the sketch if a motor direction is reversed.