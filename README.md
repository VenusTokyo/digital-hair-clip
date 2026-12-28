# Digital hair clip

A tiny screen that plays the pictures and GIFs you send from your phone. No app and no internet needed: the clip makes its own Wi-Fi and gives your phone a page to send from.

This is a working prototype on a breadboard, powered by USB. The battery, case and clip come next.

<img src="images/prototype.jpg" alt="The prototype: an ESP32 on a breadboard, joined to a small screen by eight coloured wires" width="420">

## Parts

- ESP32-C3 SuperMini
- 1.8 inch TFT display, 128 × 160, with an ST7735 chip
- Breadboard
- 8 male-to-female jumper wires
- USB-C cable that carries data

## Wiring

| Screen pin | ESP32 pin |
| --- | --- |
| VCC | 5V |
| GND | G |
| CS | 7 |
| RESET | 10 |
| A0 | 3 |
| SDA | 6 |
| SCK | 4 |
| LED | 3.3 |

Keep the USB unplugged while you wire. Check VCC and GND twice, because swapping them can kill the screen.

## Get it running

1. Press **Code**, then **Download ZIP**, and unzip it.
2. In [Arduino IDE](https://www.arduino.cc/en/software/), install the **esp32** boards by Espressif Systems and the **Adafruit ST7735 and ST7789 Library**. Choose **Install all** when it asks.
3. Choose the board **ESP32C3 Dev Module** and your port.
4. Open `screen_test/screen_test.ino` and upload it. You should see three colours, "Hello!" and a bouncing ball.
5. Open `hair_clip_wifi/hair_clip_wifi.ino`. Change `pick-your-own` to a new password of at least 8 characters, then upload.
6. On your phone, join the Wi-Fi **HairClip**, open `http://192.168.4.1`, pick a GIF and tap **Send to clip**.

Press **BOOT** on the board to turn the Wi-Fi off or on.

## If the upload stops at "Failed to start stub flasher"

On Windows, `hair_clip_wifi/flash.bat` uploads without that helper. In Arduino IDE choose **Sketch**, then **Export Compiled Binary**. Check the port and version numbers at the top of `flash.bat`, then double-click it.

## What's in here

- `hair_clip_wifi/`: the real program, the waiting cat and `flash.bat`. Keep them in the same folder.
- `screen_test/`: a small program to check your wiring.

## Help make it better

Found a problem? Open an issue and say which board and screen you have. Want to add something? Fork this, change it, test it on a real board and open a pull request. Please don't commit your own Wi-Fi password.

Ideas that would help: upload steps for Mac and Linux, other screen sizes, and a case you can wear.

## Licence

[MIT](LICENSE). Use it, change it and share it, and keep the licence note with it.
