#include <Keyboard.h>

// #define DEBUG

static const unsigned long poll_T = 5;  // ms
unsigned long last_poll = 0;

static const int NOISE_LEVEL = 32;
static const float ACTUATION_PERCENT = 0.7;

static const uint8_t pins[] = { A0, A1, A2 };

// char sensormap[3][8] = {
//   { 'd', 'u', 'z', 'e', 's', 'a', 't', 'o' },
//   { 'f', 'p', 'l', '*', 'H', '#', 'P', 'T' },
//   { 'K', 'W', 'R', 'S', 'g', '*', 'b', 'r' },
// };
char keymap[3][8] = {
  { '[', 'm', '\'', 'n', ';', 'c', 'p', 'v' },
  { 'u', 'i', 'o', 't', 'r', '1', 'e', 'w' },
  { 's', 'd', 'f', 'a', 'l', 't', 'k', 'j' },
};
int base[3][8] = { 0 };
int thresh[3][8] = { 0 };
bool pressed[3][8] = { false };

void set_scan(int scan) {
  digitalWrite(D9, scan & 1);
  digitalWrite(D8, scan & 2);
  digitalWrite(D7, scan & 4);
}

void setup() {
  #ifdef DEBUG
    Serial.begin(9600);
    while (!Serial);
  #endif

  // Analog reading
  pinMode(A0, INPUT);
  pinMode(A1, INPUT);
  pinMode(A2, INPUT);
  // Mux selection
  pinMode(D7, OUTPUT);
  pinMode(D8, OUTPUT);
  pinMode(D9, OUTPUT);
  // LED
  pinMode(17, OUTPUT);
  pinMode(16, OUTPUT);
  pinMode(25, OUTPUT);
  digitalWrite(17, LOW);
  digitalWrite(16, HIGH);
  digitalWrite(25, HIGH);

  // Base calibration
  for (int pin = 0; pin < 3; pin++) {
    for (int scan = 0; scan < 8; scan++) {
      set_scan(scan);
      delay(1);
      base[pin][scan] = analogRead(pins[pin]);
    }
  }
  digitalWrite(17, HIGH);
  digitalWrite(16, HIGH);
  digitalWrite(25, LOW);
  #ifdef DEBUG
    Serial.println("Base calibration results:");
    for (int pin = 0; pin < 3; pin++) {
      for (int scan = 0; scan < 8; scan++) {
        Serial.printf("%3d ", base[pin][scan]);
      }
      Serial.println();
    }
    Serial.println("Awaiting threshold calibration");
  #endif

  // Thresh calibration
  bool finished = false;
  while (!finished) {
    finished = true;
    for (int pin = 0; pin < 3; pin++) {
      for (int scan = 0; scan < 8; scan++) {
        set_scan(scan);
        delay(1);
        int new_thresh = abs(analogRead(pins[pin]) - base[pin][scan]);
        if (new_thresh < NOISE_LEVEL) {
          new_thresh = 0;
        }
        finished &= thresh[pin][scan] != 0 && new_thresh <= thresh[pin][scan];
        thresh[pin][scan] = max(thresh[pin][scan], new_thresh);
      }
    }
    delay(10);
  }
  for (int pin = 0; pin < 3; pin++) {
    for (int scan = 0; scan < 8; scan++) {
      thresh[pin][scan] *= ACTUATION_PERCENT;
    }
  }
  #ifdef DEBUG
    Serial.println("Threshold calibration results:");
    for (int pin = 0; pin < 3; pin++) {
      for (int scan = 0; scan < 8; scan++) {
        Serial.printf("%3d ", thresh[pin][scan]);
      }
      Serial.println();
    }
  #endif
  digitalWrite(17, HIGH);
  digitalWrite(16, LOW);
  digitalWrite(25, HIGH);
}

void loop() {
  unsigned long current_time = millis();
  if (current_time - last_poll < poll_T) {
    delay(1);
    return;
  }
  last_poll = current_time;

  bool any_pressed = false;
  for (int pin = 0; pin < 3; pin++) {
    for (int scan = 0; scan < 8; scan++) {
      set_scan(scan);
      bool new_pressed = abs(analogRead(pins[pin]) - base[pin][scan]) >= thresh[pin][scan];
      pressed[pin][scan] |= new_pressed;
      any_pressed |= new_pressed;
    }
  }

  if (!any_pressed) {
    char first_pressed;
    for (int pin = 0; pin < 3; pin++) {
      for (int scan = 0; scan < 8; scan++) {
        if (pressed[pin][scan]) {
          if (!first_pressed) {
            first_pressed = keymap[pin][scan];
            Keyboard.press(keymap[pin][scan]);
          } else {
            Keyboard.press(keymap[pin][scan]);
            Keyboard.release(keymap[pin][scan]);
          }
        }
      }
    }
    Keyboard.release(first_pressed);
    memset(pressed, 0, sizeof(pressed));
  }
}
