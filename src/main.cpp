// Sampling on core 1 (loop). Screen (displayTask) and tempo estimate (tempoTask) on core 0.
#include <Arduino.h>
#include <soc/sens_struct.h>

#include "bpm_detector.h"
#include "buttons.h"
#include "display.h"

const int AUDIO_PIN = 34;  // ADC1; input-only pin
const uint32_t SAMPLE_RATE = 8000;
const uint32_t PERIOD_US = 1000000 / SAMPLE_RATE;  // 125 us
const int COLUMN_SAMPLES = SAMPLE_RATE / 50;       // 20 ms per waveform column
const int CLIP_LOW = 20, CLIP_HIGH = 4075;         // raw values at the ADC limits

BpmDetector detector(SAMPLE_RATE);

Status shared;  // written here, copied by the display task
portMUX_TYPE sharedLock = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t drawMs = 0;  // how long the last screen update took
volatile uint32_t updateUs = 0;  // how long the last tempo estimate took
TaskHandle_t tempoHandle;
volatile bool tempoBusy = false;  // set by loop(), cleared by tempoTask when it is done

void tempoTask(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    uint32_t t = micros();
    detector.process();
    updateUs = micros() - t;
    portENTER_CRITICAL(&sharedLock);
    shared.bpm = detector.bpm();
    shared.guess = detector.guess();
    shared.holding = detector.holding();
    portEXIT_CRITICAL(&sharedLock);
    tempoBusy = false;
  }
}

// One ADC1 reading straight from the hardware registers. analogRead() goes through a large driver
// that runs from flash; with an unlucky code layout it was too slow for 8 kHz. analogRead() must
// have been called once first, to set up the pin.
static inline int IRAM_ATTR readAudio() {
  SENS.sar_meas_start1.meas1_start_sar = 0;
  SENS.sar_meas_start1.meas1_start_sar = 1;
  while (!SENS.sar_meas_start1.meas1_done_sar) {}
  return SENS.sar_meas_start1.meas1_data_sar;
}

void displayTask(void*) {
  displayBegin();
  Status s;
  for (;;) {
    portENTER_CRITICAL(&sharedLock);
    s = shared;
    portEXIT_CRITICAL(&sharedLock);
    uint32_t t = millis();
    displayDraw(s, millis());
    drawMs = millis() - t;
    vTaskDelay(pdMS_TO_TICKS(10));  // ~20 fps (drawing takes ~37 ms); also lets core 0's idle task run (watchdog)
  }
}

void setup() {
  Serial.setTxBufferSize(1024);  // so printing never makes sampling wait
  Serial.begin(115200);
  analogSetAttenuation(ADC_11db);  // ~0-3.1 V range; docs/circuit.md assumes this
  detector.setSilenceRms(25);      // raw counts, whole signal; idle ~12
  buttonsBegin();
  // higher priority than the screen, so an estimate isn't slowed by drawing
  xTaskCreatePinnedToCore(tempoTask, "tempo", 4096, nullptr, 2, &tempoHandle, 0);
  xTaskCreatePinnedToCore(displayTask, "display", 4096, nullptr, 1, nullptr, 0);
}

void loop() {
  static uint32_t next = micros();
  static float center = analogRead(AUDIO_PIN);  // tracks the ~1.65 V resting level
  static int colLo = 4095, colHi = 0, colCount = 0;
  static int levelHold = 0;  // peak deviation, decays slowly
  static uint32_t clipUntil = 0, beatMs = 0;
  static int prev1 = center, prev2 = center;  // last two readings, for the spike filter
  static uint32_t samples = 0, rate = 0, rateStart = millis(), lastUpdate = millis();
  static uint32_t lastRead = micros(), worstGap = 0;  // longest time between two samples
  static Controls controls;
  static bool rangeChanged = false;  // waiting to be given to the detector
  static uint32_t showRangeUntil = 0;
  static float sumSq = 0;  // for the overall RMS readout
  static int sumCount = 0;

  // wait for the next sample slot. After a short stall we catch up (keeps the rate exact);
  // only after a long one (>100 ms) do we give up on the missed samples.
  while ((int32_t)(micros() - next) < 0) {}
  next += PERIOD_US;
  if ((int32_t)(micros() - next) > 100000) next = micros();

  // median of the last 3 readings: removes the ESP32 ADC's single-sample spikes
  uint32_t now = micros();
  worstGap = max(worstGap, now - lastRead);
  lastRead = now;
  int r = readAudio();
  int raw = max(min(r, prev1), min(max(r, prev1), prev2));
  prev2 = prev1;
  prev1 = r;
  samples++;
  detector.addSample(raw);
  if (detector.beat()) beatMs = millis();

  center += (raw - center) * 0.0001f;  // ~1 s time constant
  sumSq += (raw - center) * (raw - center);
  sumCount++;
  if (raw < colLo) colLo = raw;
  if (raw > colHi) colHi = raw;
  if (raw <= CLIP_LOW || raw >= CLIP_HIGH) clipUntil = millis() + 1000;

  // buttons, every 1 ms
  if (samples % 8 == 0 && buttonsPoll(controls, millis())) {
    rangeChanged = true;
    showRangeUntil = millis() + 1500;
  }
  // the detector may only be changed while no estimate is running
  if (rangeChanged && !tempoBusy) {
    detector.setRange(RANGES[controls.range].min, RANGES[controls.range].max);
    rangeChanged = false;
    portENTER_CRITICAL(&sharedLock);
    shared.bpm = 0;
    shared.guess = 0;
    shared.holding = false;
    portEXIT_CRITICAL(&sharedLock);
  }

  // every 20 ms: one waveform column + level
  if (++colCount == COLUMN_SAMPLES) {
    int lo = colLo - (int)center, hi = colHi - (int)center;
    int dev = max(-lo, hi);
    levelHold = max(dev, levelHold * 15 / 16);
    int headroom = min((int)center, 4095 - (int)center);
    uint8_t pct = min(100, levelHold * 100 / max(headroom, 1));

    portENTER_CRITICAL(&sharedLock);
    shared.lo[shared.head] = lo;
    shared.hi[shared.head] = hi;
    shared.head = (shared.head + 1) % WAVE_COLS;
    shared.levelPct = pct;
    shared.clipping = millis() < clipUntil;
    shared.lastBeatMs = beatMs;
    if (controls.tapBpm > 0) {  // the beat dot follows the taps
      uint32_t period = 60000 / controls.tapBpm;
      shared.lastBeatMs = millis() - (millis() - controls.tapMs) % period;
    }
    shared.tapBpm = controls.tapBpm;
    shared.rangeMin = RANGES[controls.range].min;
    shared.rangeMax = RANGES[controls.range].max;
    shared.showRangeUntil = showRangeUntil;
    portEXIT_CRITICAL(&sharedLock);

    Serial.printf(">lo:%d\n>hi:%d\n", lo, hi);
    colLo = 4095;
    colHi = 0;
    colCount = 0;
  }

  // every 0.25 s: start a new tempo estimate, report (the values are from the previous one)
  if (millis() - lastUpdate >= 250) {
    lastUpdate += 250;
    if (!tempoBusy) {
      detector.snapshot();
      tempoBusy = true;
      xTaskNotifyGive(tempoHandle);
    }
    Serial.printf(">tap:%.1f\n>range:%d\n", controls.tapBpm, RANGES[controls.range].min);
    Serial.printf(">guess:%.2f\n>bpm:%.2f\n>conf:%.2f\n>level:%d\n>rate:%lu\n", detector.guess(), detector.bpm(), detector.confidence(),
                  shared.levelPct, (unsigned long)rate);
    Serial.printf(">rms:%.1f\n>bass:%.1f\n>drawms:%lu\n>updus:%lu\n>gapus:%lu\n", sqrtf(sumSq / max(sumCount, 1)),
                  detector.bassRms(), (unsigned long)drawMs, (unsigned long)updateUs,
                  (unsigned long)worstGap);
    worstGap = 0;
    sumSq = 0;
    sumCount = 0;
  }

  if (millis() - rateStart >= 1000) {
    rate = samples;
    samples = 0;
    rateStart += 1000;
  }
}
