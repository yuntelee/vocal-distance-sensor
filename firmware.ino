#include <Adafruit_NeoPixel.h>
#include <esp_sleep.h>
#include <driver/gpio.h>

// --- Pin Definitions ---
#define TRIG_PIN      13    // White cable
#define ECHO_PIN      17     // Black
#define NEOPIXEL_PIN  26
#define BUTTON_PIN    21
#define TFT_BL_PIN    4      // T-Display backlight

// --- Power / LED Settings ---
#define NUM_LEDS      8
#define BRIGHTNESS    20     // lower = less current (0-255)
#define IDLE_LEDS_ON  false  // true = dim blue center pair while waiting for calibration
#define REVERSE_STRIP false
#define DEBUG_SERIAL  false  // serial printing keeps the USB bridge busy; enable only to debug

// --- Distance Settings ---
#define STEP_INCHES   2.0f
#define PING_INTERVAL 120    // ms between pings (sleeps in between)
#define ECHO_TIMEOUT  15000  // us (~100 in max range)

Adafruit_NeoPixel strip(NUM_LEDS, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);

bool isCalibrated = false;
float targetInches = 0.0f;
int lastState = 99;          // last displayed state (-3..3); 99 = force refresh

float samples[3] = {0, 0, 0};
int sampleIdx = 0;
int sampleCount = 0;

#if DEBUG_SERIAL
  #define DBG(x) Serial.print(x)
  #define DBGLN(x) Serial.println(x)
#else
  #define DBG(x)
  #define DBGLN(x)
#endif

// Light sleep; wakes on timer (ms > 0) or when the button pulls GPIO 21 low
void napMs(uint32_t ms) {
#if DEBUG_SERIAL
  Serial.flush();
#endif
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  gpio_wakeup_enable((gpio_num_t)BUTTON_PIN, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  if (ms > 0) esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000ULL);
  esp_light_sleep_start();
}

void setLed(int index, uint32_t color) {
  if (index < 0 || index >= NUM_LEDS) return;
  strip.setPixelColor(REVERSE_STRIP ? (NUM_LEDS - 1 - index) : index, color);
}

float pingInches() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, ECHO_TIMEOUT);
  if (duration == 0) return -1.0f;
  float inches = duration / 148.0f;
  if (inches < 0.8f || inches > 100.0f) return -1.0f;
  return inches;
}

float median3(float a, float b, float c) {
  if ((a >= b && a <= c) || (a <= b && a >= c)) return a;
  if ((b >= a && b <= c) || (b <= a && b >= c)) return b;
  return c;
}

uint32_t colorForStep(int steps) {
  switch (steps) {
    case 0:  return strip.Color(0, 255, 0);
    case 1:  return strip.Color(150, 255, 0);
    case 2:  return strip.Color(255, 90, 0);
    default: return strip.Color(255, 0, 0);
  }
}

void ledsOff() {
  strip.clear();
  strip.show();
}

void showIdle() {
  lastState = 99;
  strip.clear();
  if (IDLE_LEDS_ON) {
    setLed(3, strip.Color(0, 0, 150));
    setLed(4, strip.Color(0, 0, 150));
  }
  strip.show();
}

void flashPixels(uint32_t color) {
  strip.fill(color);
  strip.show();
  delay(120);
  ledsOff();
  delay(100);
}

// Only touches the strip if the displayed state changed
void updateLEDs(float currentInches) {
  float diff = currentInches - targetInches;
  int state = 0;                       // + = farther (right), - = closer (left)
  if (fabsf(diff) > STEP_INCHES) {
    int steps = constrain((int)ceilf((fabsf(diff) - STEP_INCHES) / STEP_INCHES), 1, 3);
    state = (diff > 0) ? steps : -steps;
  }
  if (state == lastState) return;
  lastState = state;

  strip.clear();
  int steps = abs(state);
  uint32_t c = colorForStep(steps);
  if (state == 0) {
    setLed(3, c); setLed(4, c);
  } else if (state > 0) {
    for (int i = 3; i <= 4 + steps; i++) setLed(i, c);
  } else {
    for (int i = 3 - steps; i <= 4; i++) setLed(i, c);
  }
  strip.show();
}

void calibrateTarget() {
  float sum = 0; int valid = 0;
  for (int i = 0; i < 5; i++) {
    float d = pingInches();
    if (d > 0) { sum += d; valid++; }
    delay(50);
  }
  if (valid > 0) {
    targetInches = sum / valid;
    isCalibrated = true;
    for (int i = 0; i < 3; i++) samples[i] = targetInches;
    sampleCount = 3;
    DBG("Calibrated target: "); DBG(targetInches); DBGLN(" in");
    flashPixels(strip.Color(0, 120, 255));
    lastState = 99;
    updateLEDs(targetInches);
  } else {
    DBGLN("Calibration failed");
    flashPixels(strip.Color(255, 0, 0));
    if (!isCalibrated) showIdle();
    else lastState = 99;
  }
}

void setup() {
  setCpuFrequencyMhz(80);              // plenty for this job

  pinMode(TFT_BL_PIN, OUTPUT);
  digitalWrite(TFT_BL_PIN, LOW);       // backlight off (biggest saving)

#if DEBUG_SERIAL
  Serial.begin(115200);
#endif

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  strip.begin();
  strip.setBrightness(BRIGHTNESS);
  strip.clear();

  // Minimal boot check: one dim pixel, 150 ms
  strip.setPixelColor(0, strip.Color(0, 255, 0));
  strip.show();
  delay(150);
  showIdle();
}

void loop() {
  // 1. Button (debounced by re-check)
  if (digitalRead(BUTTON_PIN) == LOW) {
    delay(30);
    if (digitalRead(BUTTON_PIN) == LOW) {
      calibrateTarget();
      while (digitalRead(BUTTON_PIN) == LOW) delay(10);   // wait for release
      delay(30);
    }
  }

  // 2. Not calibrated: sleep until the button is pressed
  if (!isCalibrated) {
    napMs(0);
    return;
  }

  // 3. Ping, filter, update
  float d = pingInches();
  if (d > 0.0f) {
    samples[sampleIdx] = d;
    sampleIdx = (sampleIdx + 1) % 3;
    if (sampleCount < 3) sampleCount++;
    float smooth = (sampleCount == 3) ? median3(samples[0], samples[1], samples[2]) : d;
    updateLEDs(smooth);
    DBG("Target: "); DBG(targetInches); DBG(" | Current: "); DBG(smooth);
    DBG(" | Diff: "); DBGLN(smooth - targetInches);
  }

  // 4. Sleep until next ping (or button)
  napMs(PING_INTERVAL);
}
