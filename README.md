# Robo Waiter

## Get the APK (free, no Android Studio)
1. Make a GitHub account and a new repository.
2. Upload everything in this folder, including the hidden `.github` folder (use a computer for this).
3. Open the **Actions** tab, wait for "Build APK" to finish, and download **RoboWaiter-apk**.
4. Unzip it, copy `app-debug.apk` to the phone, and install it (allow "unknown apps").

Android Studio also works: open the folder, then Build > Build APK.

## Connect the robot (ESP32)
1. In Arduino IDE install the "esp32 by Espressif" board package, choose "ESP32 Dev Module", and upload `arduino/robot/robot.ino`.
2. Pair **DOB** in phone Bluetooth settings.
3. In the app, tap **Bot Connect** and pick DOB.

## Calibrate
With the wheels on the floor, set a 1 m route and adjust `MS_PER_METRE`. Then set a 90 degree turn and adjust `MS_PER_DEGREE`.

## Good to know
- The map position is estimated from the commands sent. It is not measured by sensors.
- There is no obstacle detection. Keep a hand near STOP, especially around people and hot drinks.
