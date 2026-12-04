#include <Audio.h>
#include <Wire.h>

AudioInputI2S  i2sIn;
AudioOutputI2S i2sOut;
AudioConnection c1(i2sIn, 0, i2sOut, 0);
AudioConnection c2(i2sIn, 0, i2sOut, 1);
AudioControlSGTL5000 sgtl;

static void scan() {
  int n = 0;
  for (int a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.print("  found 0x");
      Serial.println(a, HEX);
      n++;
    }
  }
  if (!n) Serial.println("  nothing found");
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}

  AudioMemory(12);        // starts the I2S clocks (MCLK) via the objects above
  Wire.begin();
  delay(100);

  Serial.println("scan with clocks running:");
  scan();

  Serial.println("calling sgtl.enable()...");
  sgtl.enable();
  delay(100);

  Serial.println("scan after enable():");
  scan();

  // read CHIP_ID (register 0x0000) over I2C; a working SGTL5000 returns 0xA0xx
  Wire.beginTransmission(0x0A);
  Wire.write(0x00);
  Wire.write(0x00);
  int e = Wire.endTransmission(false);
  Serial.print("chip id read, I2C error code ");
  Serial.print(e);
  if (e == 0 && Wire.requestFrom(0x0A, 2) == 2) {
    int hi = Wire.read();
    int lo = Wire.read();
    Serial.print(", id = 0x");
    Serial.println((hi << 8) | lo, HEX);
  } else {
    Serial.println(", no reply");
  }

  Serial.println("done");
}

void loop() {}