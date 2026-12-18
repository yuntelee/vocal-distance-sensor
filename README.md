# Vocal Distance Sensor

A screenless, microphone-mountable ultrasonic distance sensor built to help vocalists maintain consistent mic positioning across takes.

## Why This Exists
Microphone distance directly shapes vocal tone through the proximity effect and direct-to-room sound ratio. Instead of forcing a singer to read numbers off a screen mid-take, this device delivers peripheral, tactile-first feedback: press one physical button to lock in your target distance, then track drift out of the corner of your eye via color and LED position.

## How It Works
1. Mount the 3D-printed enclosure to a microphone or stand.
2. Position yourself at your ideal recording distance and press the tactile button to calibrate the target.
3. Monitor position peripherally on the 8-LED NeoPixel bar:
   - **On Target (±2 in):** Center two LEDs glow green.
   - **Too Close / Too Far:** Active LED shifts left or right every 2 inches of drift, transitioning from green to amber to red.

## Hardware
- LilyGO TTGO T-Display ESP32
- HC-SR04 Ultrasonic Sensor
- 8-LED RGB NeoPixel Stick (+ 220Ω resistor)
- Button
- 3-part 3D-printed main housing, mic clamp, and sliding retention bar

## Software & Dependencies
- Arduino framework for ESP32
- `Adafruit_NeoPixel` library (configured for `NEO_GRBW + NEO_KHZ800`)
