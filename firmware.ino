static const unsigned long poll_T = 5;  // ms
unsigned long last_poll = 0;

static const int NOISE_LEVEL = 32;
static const float ACTUATION_PERCENT = 0.7;

// The sensors are wired to the muxes in this pattern:
//   A0: d u z e s a t o
//   A1: f p l * H # P T
//   A2: K W R S g * b r
// Gemini PR sends six bytes laid out in this pattern (unused keys ignored):
//   0: - # - - - - -
//   1: S - T K P W H
//   2: R a o * * - -
//   3: - - - e u f r
//   4: p b l g t s d
//   5: - - - - - - z
// The following arrays indexed by a scan coordinate give the byte in Gemini PR
static const int scan_to_byte[3][8] = {
  { 4, 3, 5, 3, 4, 2, 4, 2 },
  { 3, 4, 4, 2, 1, 0, 1, 1 },
  { 1, 1, 2, 1, 4, 2, 4, 3 },
};
static const int scan_to_bit[3][8] = {
  { 0, 2, 0, 3, 1, 5, 2, 4 },
  { 1, 6, 4, 3, 0, 5, 2, 4 },
  { 3, 1, 6, 6, 3, 2, 5, 0 },
};

static const uint8_t pins[] = { A0, A1, A2 };

int base[3][8] = { 0 };
int thresh[3][8] = { 0 };
bool pressed[3][8] = { false };
char buffer[6] = {0};
char empty_buffer[6] = {0b10000000, 0, 0, 0, 0, 0};

void set_scan(int scan) {
  digitalWrite(D9, scan & 1);
  digitalWrite(D8, scan & 2);
  digitalWrite(D7, scan & 4);
}

void setup() {
  Serial.begin(9600);
  while (!Serial);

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
    delay(1);
  }
  for (int pin = 0; pin < 3; pin++) {
    for (int scan = 0; scan < 8; scan++) {
      thresh[pin][scan] *= ACTUATION_PERCENT;
    }
  }
  digitalWrite(17, HIGH);
  digitalWrite(16, HIGH);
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
    memcpy(buffer, empty_buffer, sizeof(buffer));

    bool send_stroke = false;
    for (int pin = 0; pin < 3; pin++) {
      for (int scan = 0; scan < 8; scan++) {
        if (pressed[pin][scan]) {
          send_stroke = true;
          buffer[scan_to_byte[pin][scan]] |= 1 << scan_to_bit[pin][scan];
        }
      }
    }

    if (send_stroke) {
      Serial.write(buffer, sizeof(buffer));
    }

    memset(pressed, 0, sizeof(pressed));
  }
}