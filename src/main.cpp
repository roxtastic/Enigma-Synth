#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "Adafruit_MPR121.h"
Adafruit_MPR121 mpr121;

// ================= PINI =================
#define PWM_PIN      9    // PB1 OC1A
#define TTP_SDO     10    // PB2
#define TTP_SCL     12    // PB4
#define HW017_PIN    2    // PD2

// ===== BUTOANE OCTAVA =====
#define BTN_OCT12   4     // PD4
#define BTN_OCT34   3     // PD3
#define BTN_OCT56   A3    // PC3

// ===== BUTOANE WAVE =====
#define BTN_SINE    5     // PD5
#define BTN_SQUARE  6     // PD6
#define BTN_TRI     7     // PD7

#define POT_TEMPO   A0    // PC0
#define POT_FREQ    A1    // PC1

// ================= LCD =================
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================= NOTE =================
const float noteFreqs[8] = {
  261.63,
  293.66,
  329.63,
  349.23,
  392.00,
  440.00,
  493.88,
  523.25
};

const char* noteNames[8] = {
  "DO ",
  "RE ",
  "MI ",
  "FA ",
  "SOL",
  "LA ",
  "SI ",
  "DO2"
};

// ================= UNDE =================
#define WAVE_SQUARE    0
#define WAVE_SINE      1
#define WAVE_TRIANGLE  2
#define WAVE_SAW       3

const char* waveNames[4] = {
  "PATRAT",
  "SINE",
  "TRI",
  "SAW"
};

// ================= VARIABILE =================
int octava = 4;
bool oct12Toggle = false;
bool oct34Toggle = false;
bool oct56Toggle = false;
int waveType = WAVE_SQUARE;

int currentNote = -1;
float freqModifier = 1.0;

bool stutterOn = false;

unsigned long stutterTimer = 0;
unsigned long lcdTimer = 0;
bool soundWasPlaying = false;

// ================= TTP229 =================
uint8_t readTTP229() {

  uint8_t data = 0;

  for(int i = 0; i < 8; i++) {

    digitalWrite(TTP_SCL, LOW);
    delayMicroseconds(2);

    if(digitalRead(TTP_SDO) == LOW) {
      data |= (1 << i);
    }

    digitalWrite(TTP_SCL, HIGH);
    delayMicroseconds(2);
  }

  return data;
}

int getFirstKey(uint8_t keys) {

  for(int i=0;i<8;i++) {
    if(keys & (1 << i)) {
      return i;
    }
  }

  return -1;
}

// ================= FRECVENTA =================
float calcFreq(int noteIdx) {

  float freq = noteFreqs[noteIdx];
  int diff = octava - 4;
  if(diff > 0) {
    for(int i=0;i<diff;i++) {
      freq *= 2.0;
    }
  }

  if(diff < 0) {
    for(int i=0;i<-diff;i++) {
      freq /= 2.0;
    }
  }
  freq *= freqModifier;

  return freq;
}

// ================= AUDIO =================
void playFreq(float freq) {
   static float lastFreq = 0;
  static int lastWave = -1;

  if(freq == lastFreq && waveType == lastWave && soundWasPlaying) return;
  lastFreq = freq;
  lastWave = waveType;
  soundWasPlaying = true;

  noTone(PWM_PIN);

  long top = (16000000L / (2L * freq)) - 1;

  if(top < 1) top = 1;

  TCCR1A = 0;
  TCCR1B = 0;

  switch(waveType) {
    case WAVE_SQUARE:

      TCCR1A =
        _BV(COM1A1) |
        _BV(WGM11);

      TCCR1B =
        _BV(WGM13) |
        _BV(WGM12) |
        _BV(CS10);

      ICR1 = top;
      OCR1A = top / 2;
    break;

    default:
      tone(PWM_PIN, (unsigned int)freq);

    break;
  }
}

void stopSound() {

  noTone(PWM_PIN);
  TCCR1A = 0;
  TCCR1B = 0;
  soundWasPlaying = false;
  digitalWrite(PWM_PIN, LOW);
}

// ================= LCD =================
void updateLCD(int noteIdx, float freq) {
  if(millis() - lcdTimer < 150) return;
  lcdTimer = millis();
  lcd.clear();
  if(noteIdx >= 0) {
    lcd.setCursor(0,0);
    lcd.print(noteNames[noteIdx]);
    lcd.print(" OCT:");
    lcd.print(octava);
    lcd.setCursor(0,1);
    lcd.print((int)freq);
    lcd.print("Hz ");
    lcd.print(waveNames[waveType]);
  } else {

    lcd.setCursor(0,0);
    lcd.print("ENIGMA SYNTH");
    lcd.setCursor(0,1);
    lcd.print("OCT:");
    lcd.print(octava);
    lcd.print(" ");
    lcd.print(waveNames[waveType]);
  }
}

// ================= SETUP =================
void setup() {

  pinMode(TTP_SCL, OUTPUT);
  pinMode(TTP_SDO, INPUT);
  digitalWrite(TTP_SCL, HIGH);
  pinMode(HW017_PIN, INPUT_PULLUP);

pinMode(BTN_OCT12, INPUT_PULLUP);
pinMode(BTN_OCT34, INPUT_PULLUP);
pinMode(BTN_OCT56, INPUT_PULLUP);

pinMode(BTN_SINE, INPUT_PULLUP);
pinMode(BTN_SQUARE, INPUT_PULLUP);
pinMode(BTN_TRI, INPUT_PULLUP);

  pinMode(PWM_PIN, OUTPUT);

  Wire.begin();
  // MPR121
  if(!mpr121.begin(0x5A)) {
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("MPR121 ERROR!");
    while(1);
  }

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0,0);
  lcd.print("ENIGMA SYNTH");
  lcd.setCursor(0,1);
  lcd.print("BOOT...");
  delay(1000);
}

// ================= LOOP =================
void loop() {

 // ================= BUTOANE =================
  static bool lastOct12  = HIGH;
  static bool lastOct34  = HIGH;
  static bool lastOct56  = HIGH;
  static bool lastSine   = HIGH;
  static bool lastSquare = HIGH;
  static bool lastTri    = HIGH;

  bool oct12Now  = digitalRead(BTN_OCT12);
  bool oct34Now  = digitalRead(BTN_OCT34);
  bool oct56Now  = digitalRead(BTN_OCT56);
  bool sineNow   = digitalRead(BTN_SINE);
  bool squareNow = digitalRead(BTN_SQUARE);
  bool triNow    = digitalRead(BTN_TRI);

  // OCTAVE
  if(lastOct12 == HIGH && oct12Now == LOW) {
    oct12Toggle = !oct12Toggle;
    octava = oct12Toggle ? 1 : 2;
  }
  if(lastOct34 == HIGH && oct34Now == LOW) {
    oct34Toggle = !oct34Toggle;
    octava = oct34Toggle ? 3 : 4;
  }
  if(lastOct56 == HIGH && oct56Now == LOW) {
    oct56Toggle = !oct56Toggle;
    octava = oct56Toggle ? 5 : 6;
  }

  // WAVEFORMS
  if(lastSine   == HIGH && sineNow   == LOW) waveType = WAVE_SINE;
  if(lastSquare == HIGH && squareNow == LOW) waveType = WAVE_SQUARE;
  if(lastTri    == HIGH && triNow    == LOW) waveType = WAVE_TRIANGLE;

  // UPDATE STARI
  lastOct12  = oct12Now;  lastOct34  = oct34Now;  lastOct56  = oct56Now;
  lastSine   = sineNow;   lastSquare = squareNow; lastTri    = triNow;

  // POTENTIOMETRU FRECVENTA
  static unsigned long potTimer = 0;
  if(millis() - potTimer > 50) {
    potTimer = millis();
    int potValue = analogRead(POT_FREQ);
    freqModifier = map(potValue, 0, 1023, 75, 125) / 100.0;
  }

  // ================= TTP229 =================
  uint8_t keys = readTTP229();
  int detectedNote = getFirstKey(keys);

  // ================= MPR121 =================
  uint16_t touched = mpr121.touched();
  
  for(int i = 0; i < 8; i++) {
    if(touched & (1 << i)) {
      detectedNote = i;
      break;
    }
  }

  static int lastKeyboardNote = -1;
  if(detectedNote >= 0) {
    lastKeyboardNote = detectedNote;
  }

  bool freezeActive = (digitalRead(HW017_PIN) == LOW);
  if(freezeActive && lastKeyboardNote >= 0) {
    currentNote = lastKeyboardNote;
  } else {
    currentNote = detectedNote;
  }

  // ================= AUDIO =================
  if(currentNote >= 0) {

    float freq = calcFreq(currentNote);

    // GATE normal controlat de POT_TEMPO
    static unsigned long gateTimer = 0;
    static bool gateOn = false;

    int potGate     = analogRead(POT_TEMPO);
    int dutyPercent = map(potGate, 0, 1023, 5, 95);
    int gateOnTime  = dutyPercent;
    int gateOffTime = 100 - dutyPercent;
    unsigned long now     = millis();
    unsigned long elapsed = now - gateTimer;
    if(gateOn && elapsed >= (unsigned long)gateOnTime) {
      gateOn    = false;
      gateTimer = now;
      stopSound();
    } else if(!gateOn && elapsed >= (unsigned long)gateOffTime) {
      gateOn    = true;
      gateTimer = now;
      playFreq(freq);
    }
    updateLCD(currentNote, freq);
  } else {
    stopSound();
    updateLCD(-1, 0);
  }
}