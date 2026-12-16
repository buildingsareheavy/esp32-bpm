#include <Arduino.h>
#include <U8g2lib.h>

const int AUDIO_PIN = 34;  // ADC1; input-only pin

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

void setup() {
  Serial.begin(115200);
  analogSetAttenuation(ADC_11db);  // ~0-3.1 V range; docs/circuit.md assumes this

  u8g2.setI2CAddress(0x3C * 2);
  u8g2.begin();
  u8g2.setPowerSave(0);
  u8g2.setContrast(255);

  // Static screen for now, so drawing doesn't slow down the readings.
  u8g2.clearBuffer();
  u8g2.drawFrame(0, 0, 128, 64);
  u8g2.setFont(u8g2_font_ncenB14_tr);
  u8g2.drawStr(10, 38, "BPM 128");
  u8g2.sendBuffer();
}

void loop() {
  int raw = analogRead(AUDIO_PIN);
  int mv = analogReadMilliVolts(AUDIO_PIN);
  Serial.printf("raw:%d mV:%d\n", raw, mv);
  delay(100);
}
