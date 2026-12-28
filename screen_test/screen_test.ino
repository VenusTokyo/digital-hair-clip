// Checks the wiring: three colours, the word Hello, then a bouncing ball.
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// Which ESP32 pin each screen wire goes to
#define TFT_SCK   4
#define TFT_MOSI  6
#define TFT_CS    7
#define TFT_DC    3
#define TFT_RST  10

Adafruit_ST7735 tft = Adafruit_ST7735(&SPI, TFT_CS, TFT_DC, TFT_RST);

int x = 64, y = 80;   // where the ball is
int dx = 3, dy = 2;   // how far it moves each time
const int R = 10;     // how big it is

void setup() {
  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(0);

  // 1. Three colours
  tft.fillScreen(ST77XX_RED);   delay(700);
  tft.fillScreen(ST77XX_GREEN); delay(700);
  tft.fillScreen(ST77XX_BLUE);  delay(700);

  // 2. Some text
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(10, 60);
  tft.print("Hello!");
  delay(1500);
  tft.fillScreen(ST77XX_BLACK);
}

void loop() {
  // 3. A bouncing ball: rub it out, move it, draw it again
  tft.fillCircle(x, y, R, ST77XX_BLACK);
  x += dx;
  y += dy;
  if (x <= R || x >= tft.width()  - R) dx = -dx;
  if (y <= R || y >= tft.height() - R) dy = -dy;
  tft.fillCircle(x, y, R, ST77XX_MAGENTA);
  delay(20);
}
