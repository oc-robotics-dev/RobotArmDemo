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