# Sky Rider

A mobile-first plane game: tilt your phone to fly through gold rings, shoot down mines and enemy planes, over fields, sea and mountains. Play it at **https://pramodjodhani.github.io/sky-rider/**.

It also works with a homemade controller: an MPU6050 gyro and a push button on an ESP32 (or Arduino), streaming tilt to the game over USB. Set that up from the game's Settings → Arduino / ESP32 gyro controller.

## Play on a phone

Open the link, choose **Tilt phone** (or **Touch**) and tap **Play**. The game goes full screen in landscape. Hold the phone sideways like a steering wheel and turn it to steer. Tap anywhere or press **FIRE** to shoot. The plane lines itself up with the rings vertically, so you mostly just steer left and right.

## The hardware controller

- `firmware/sky_controller/sky_controller.ino` reads the gyro and button and sends `pitch,roll,button` lines at about 60 Hz over serial (115200 baud)
- `docs/index.html` is the game, a single HTML file that reads the controller with the Web Serial API

### Parts

- ESP32 DevKit (an Arduino Uno or Nano also works)
- MPU6050 gyro/accelerometer module (GY-521)
- 1 push button
- Jumper wires and a small flat board to mount everything on

### Wiring

| Part | ESP32 | Arduino Uno / Nano |
|---|---|---|
| MPU6050 VCC | 3V3 | 5V |
| MPU6050 GND | GND | GND |
| MPU6050 SDA | GPIO 21 | A4 |
| MPU6050 SCL | GPIO 22 | A5 |
| Button leg 1 | GPIO 4 | D2 |
| Button leg 2 | GND | GND |

The button uses the board's internal pull-up, so you don't need a resistor.

### Flash the firmware

1. Open `firmware/sky_controller/sky_controller.ino` in the Arduino IDE. It doesn't need any extra libraries.
2. Select your board (for example "ESP32 Dev Module") and its port, then upload.
3. After power-up, keep the board flat and still for about 2 seconds while the gyro calibrates.
4. Optional: open the Serial Monitor at 115200 baud. You should see lines like `-3.2,1.5,0`.

### Connect it

Web Serial needs **Chrome or Edge on a desktop or laptop**, and the page has to be served over HTTPS or opened as a local file.

- **GitHub Pages (recommended):** go to Settings → Pages, choose "Deploy from a branch", pick `main` and the `/docs` folder, and save. The game will be at `https://<user>.github.io/sky-rider/`.
- **Local:** double-click `docs/index.html` to open it in Chrome.

Then:

1. Click **Connect gyro controller** and choose the ESP32's port (usually listed as CP210x or CH340).
2. Hold the board in the position you'll fly from and press **Set center**.
3. If a direction feels backwards, use the **Invert** or **Swap axes** options. Which one you need depends on how the gyro is mounted.
4. Press the button (or **Start flying**) to play. Hold the button for rapid fire.

If you don't have the hardware yet, you can play with the arrow keys or WASD and Space, or with the mouse and a click.

### Serial protocol

Controller → game, one line per reading:

```
pitch,roll,button      e.g.  -12.4,8.1,1
```

Angles are in degrees, and `button` is `1` while the button is pressed. Game → controller: sending `c` recalibrates the gyro bias, and the controller replies with `CALIBRATED`.

## Ideas

- Bluetooth (BLE) so the board doesn't need a cable
- A vibration motor that buzzes when you hit a mine
- Power-ups such as a shield or double points
