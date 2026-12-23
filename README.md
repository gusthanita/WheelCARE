# WheelCARE

A small-scale prototype of a smart IoT wheelchair for moving patients inside a hospital. It was built for the Healthcare IoT Innovation & Solution Challenge (ICT CUP 2025) and placed 1st runner-up.

The prototype is a small robot car standing in for a real wheelchair, built to demonstrate the idea on a budget of about 500 THB.

![WheelCARE prototype](images/prototype.jpg)

| Following the line to a destination | Control app (Blynk) |
|---|---|
| <img src="images/line-following.jpg" width="480" alt="Prototype on the line track"> | <img src="images/blynk-app.jpg" width="220" alt="Blynk app screen"> |

## What it does

- **Auto mode:** follows a line on the floor using two IR sensors
- **Destinations:** Counter, Room A, Pharmacy and Parking, chosen in the Blynk app and confirmed by RFID tags on the floor
- **Obstacle stop:** stops when something is closer than 30 cm and resumes when the path is clear (it does not steer around it)
- **Manual mode:** driven with a joystick in the Blynk app
- **Emergency stop:** a button in the app stops the car and switches to Manual mode
- **Dashboard:** live status, sensor readings and arrival counts

## Hardware

ESP32, two TCRT5000 IR sensors, HC-SR04 ultrasonic sensor, MFRC522 RFID reader, motor driver and a 2WD car chassis.

| Part | ESP32 pins |
|---|---|
| Motor driver IN1–IN4 | 26, 27, 14, 12 |
| Line sensors (left, right) | 32, 25 |
| Ultrasonic (TRIG, ECHO) | 5, 4 |
| RFID (SS, RST) | 21, 22 |
| RFID SPI (SCK, MISO, MOSI) | ESP32 defaults: 18, 19, 23 |

## Blynk virtual pins

| Pin | Use |
|---|---|
| V0 | Auto / Manual mode |
| V1, V2 | Joystick X, Y |
| V3 | Destination |
| V4 | Status text |
| V5, V6, V12 | Arrival count: Room A, Pharmacy, Counter |
| V7 | Vehicle on/off |
| V8 | Emergency stop |
| V10 | Reset counters |
| V11 | Line sensor readings |

## Run it

1. Install the ESP32 board package and the `Blynk` and `MFRC522` libraries in Arduino IDE.
2. Copy `WheelCARE/secrets.example.h` to `WheelCARE/secrets.h` and fill in your Wi-Fi and Blynk values.
3. Replace the RFID UIDs in `WheelCARE.ino` with those of your own tags.
4. Upload to the ESP32.

## Limitations

- Obstacle detection works in Auto mode only.
- The route logic is specific to the competition map: at an intersection the car turns right for Pharmacy and goes straight otherwise.

## Team and my role

Team of three. I assembled the car, did the wiring, wrote the device code and set up the Blynk backend. The code was written with AI assistance. I also wrote the pitch script and made the slides with a teammate.
