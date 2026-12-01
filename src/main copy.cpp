#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// --- CONFIGURATION MATÉRIELLE ESP32-C3 ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define I2C_SDA 8
#define I2C_SCL 9
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// Tes 5 Potentiomètres 100k
#define POT_TEMPO 10 // Vitesse du morceau (145 à 195 BPM)
#define POT_CUTOFF 3 // Ouverture du filtre de la basse
#define POT_RESO 2   // Résonance "Acid" du filtre
#define POT_DECAY 1  // Longueur / Claquement de la note de basse
#define POT_DRIVE 0  // Saturation / Puissance de la basse

// Boutons & Sortie Audio
#define BTN_PATTERN 5 // Bouton 1 : Change la mélodie et la ligne de basse
#define BTN_BACKING 6 // Bouton 2 : Active/Coupe le Kick + la Mélodie joyeuse
#define PIN_AUDIO 7   // Sortie PWM Audio

#define SAMPLE_RATE 22050
hw_timer_t *audioTimer = NULL;
bool hasDisplay = false;

// =========================================================================
// CÂBLES DE PATCH VIRTUELS
// =========================================================================
volatile float cable_Bass_Freq = 43.65;
volatile bool cable_Bass_Gate = false;
volatile float cable_Backing_Out = 0.0;

volatile float cable_VCO_Saw = 0.0;
volatile float cable_VCO_Sq = 0.0;
volatile float cable_Sub_Out = 0.0;
volatile float cable_Env_Out = 0.0;
volatile float cable_VCF_Out = 0.0;
volatile float cable_Bass_Final = 0.0;

// Variable de contrôle pour le moniteur série
volatile uint32_t debugPwmOut = 512;

// =========================================================================
// PARTIE A : SÉQUENCEUR, KICK & MÉLODIE JOYEUSE (DRAM_ATTR = sûr en ISR)
// =========================================================================
const DRAM_ATTR float noteFreqs[] = {
    32.70, 34.65, 36.71, 38.89, 41.20, 43.65, 46.25, 49.00, 51.91, 55.00, 58.27, 61.74,             // C1 - B1
    65.41, 69.30, 73.42, 77.78, 82.41, 87.31, 92.50, 98.00, 103.83, 110.00, 116.54, 123.47,         // C2 - B2
    130.81, 138.59, 146.83, 155.56, 164.81, 174.61, 185.00, 196.00, 207.65, 220.00, 233.08, 246.94, // C3 - B3
    261.63, 277.18, 293.66, 311.13, 329.63, 349.23, 369.99, 392.00, 415.30, 440.00, 466.16, 493.88, // C4 - B4
    523.25                                                                                          // C5
};

const DRAM_ATTR uint8_t bassPatterns[3][16] = {
    {0, 0, 48, 48, 0, 0, 52, 52, 0, 0, 53, 53, 0, 0, 55, 52},
    {36, 48, 36, 48, 40, 52, 40, 52, 41, 53, 41, 53, 43, 55, 43, 55},
    {36, 36, 48, 36, 41, 41, 53, 41, 43, 43, 55, 43, 40, 40, 52, 43}};

const DRAM_ATTR uint8_t melodyPatterns[3][16] = {
    {60, 0, 64, 0, 67, 0, 64, 67, 69, 0, 67, 0, 64, 0, 62, 0},
    {72, 0, 67, 64, 67, 0, 72, 0, 69, 0, 65, 69, 67, 0, 64, 67},
    {60, 64, 67, 72, 67, 64, 60, 0, 65, 69, 72, 69, 67, 64, 62, 67}};

volatile int currentPattern = 0;
volatile int currentStep = 0;
volatile bool backingEnabled = true;
volatile unsigned long clockCounter = 0;
volatile unsigned long samplesPerStep = 1850;

volatile float kick_Phase = 0.0, kick_Env = 0.0;
volatile float mel_Phase = 0.0, mel_Env = 0.0, mel_Freq = 261.63;

void IRAM_ATTR module_ESP32_SequencerAndBacking()
{
  clockCounter++;
  if (clockCounter >= samplesPerStep)
  {
    clockCounter = 0;

    uint8_t bNote = bassPatterns[currentPattern][currentStep];
    if (bNote >= 24 && bNote <= 72)
    {
      cable_Bass_Freq = noteFreqs[bNote - 24];
      cable_Bass_Gate = true;
    }
    else
    {
      cable_Bass_Gate = false;
    }

    if (backingEnabled)
    {
      if (currentStep % 4 == 0)
      {
        kick_Env = 1.0;
        kick_Phase = 0.0;
      }
      uint8_t mNote = melodyPatterns[currentPattern][currentStep];
      if (mNote >= 24 && mNote <= 72)
      {
        mel_Freq = noteFreqs[mNote - 24];
        mel_Env = 1.0;
      }
    }
    currentStep = (currentStep + 1) % 16;
  }
  else
  {
    if (clockCounter > 120)
      cable_Bass_Gate = false;
  }

  float kickSound = 0.0;
  float melSound = 0.0;

  if (backingEnabled)
  {
    kick_Env *= 0.9993;
    if (kick_Env > 0.01)
    {
      float kFreq = 42.0 + (kick_Env * kick_Env * 120.0);
      kick_Phase += kFreq / (float)SAMPLE_RATE;
      if (kick_Phase >= 1.0)
        kick_Phase -= 1.0;
      float kWave = (kick_Phase < 0.5) ? (kick_Phase * 4.0 - 1.0) : (3.0 - kick_Phase * 4.0);
      kickSound = kWave * kick_Env * 0.75;
    }

    mel_Env *= 0.9994;
    if (mel_Env > 0.01)
    {
      mel_Phase += mel_Freq / (float)SAMPLE_RATE;
      if (mel_Phase >= 1.0)
        mel_Phase -= 1.0;
      float mWave = (mel_Phase < 0.35) ? 1.0 : -1.0;
      melSound = mWave * mel_Env * 0.22;
    }
  }
  cable_Backing_Out = kickSound + melSound;
}

// =========================================================================
// PARTIE B : SIMULATION BASSE ANALOGIQUE
// =========================================================================
volatile float vco_Cap = 0.0;
volatile bool lastSqHigh = false, subState = false;
volatile float env_Cap = 0.0, env_Decay = 0.9992;
volatile float vcf_Cutoff = 0.2, vcf_Reso = 0.5, vcf_Cap1 = 0.0, vcf_Cap2 = 0.0;
volatile float vca_Drive = 2.0;

void IRAM_ATTR module_AnalogBass_Simulation()
{
  float pitchZap = cable_Bass_Freq * (1.0 + env_Cap * env_Cap * 0.35);
  vco_Cap += pitchZap / (float)SAMPLE_RATE;
  if (vco_Cap >= 1.0)
    vco_Cap -= 1.0;
  cable_VCO_Saw = (vco_Cap * 2.0) - 1.0;
  cable_VCO_Sq = (vco_Cap < 0.5) ? 1.0 : -1.0;

  bool sqHigh = (cable_VCO_Sq > 0.0);
  if (sqHigh && !lastSqHigh)
    subState = !subState;
  lastSqHigh = sqHigh;
  cable_Sub_Out = subState ? 1.0 : -1.0;

  float bassMix = (cable_VCO_Saw * 0.60) + (cable_Sub_Out * 0.40);

  if (cable_Bass_Gate)
    env_Cap = 1.0;
  else
    env_Cap *= env_Decay;
  cable_Env_Out = env_Cap;

  float totalCut = vcf_Cutoff + (cable_Env_Out * 0.55);
  if (totalCut > 0.88)
    totalCut = 0.88;
  if (totalCut < 0.02)
    totalCut = 0.02;

  float feedback = (vcf_Reso * 3.6) * (vcf_Cap1 - vcf_Cap2);
  vcf_Cap1 += totalCut * (bassMix - vcf_Cap1 + feedback);
  vcf_Cap2 += totalCut * (vcf_Cap1 - vcf_Cap2);
  cable_VCF_Out = vcf_Cap2;

  float amp = cable_VCF_Out * cable_Env_Out * vca_Drive;
  if (amp > 1.0)
    amp = 1.0;
  if (amp < -1.0)
    amp = -1.0;
  cable_Bass_Final = amp;
}

// =========================================================================
// INTERRUPTION AUDIO & MIXAGE FINAL
// =========================================================================
void IRAM_ATTR onAudioTimer()
{
  module_ESP32_SequencerAndBacking();
  module_AnalogBass_Simulation();

  float masterOut = (cable_Bass_Final * 0.65) + (cable_Backing_Out * 0.55);
  if (masterOut > 1.0)
    masterOut = 1.0;
  if (masterOut < -1.0)
    masterOut = -1.0;

  uint32_t pwmOut = (uint32_t)((masterOut + 1.0) * 511.5);
  if (pwmOut > 1023)
    pwmOut = 1023;

  debugPwmOut = pwmOut;
  ledcWrite(PIN_AUDIO, pwmOut);
}

// =========================================================================
// SETUP & LOOP
// =========================================================================
void setup()
{
  Serial.begin(115200);
  delay(2000);
  Serial.println("Demarrage du Synthe ESP32-C3...");

  // Boutons avec résistance interne
  pinMode(BTN_PATTERN, INPUT_PULLUP);
  pinMode(BTN_BACKING, INPUT_PULLUP);

  // Initialisation Écran OLED (non bloquant si absent)
  Wire.begin(I2C_SDA, I2C_SCL);
  if (display.begin(SSD1306_SWITCHCAPVCC, 0x3C))
  {
    hasDisplay = true;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println("ESP32-C3 RAVE SYNTH");
    display.display();
  }
  else
  {
    Serial.println("Info: Ecran OLED non detecte (continue sans ecran).");
  }

  // Configuration PWM Audio (78125 Hz en 10 bits = parfait pour horloge 80MHz)
  pinMode(PIN_AUDIO, OUTPUT);
  if (!ledcAttach(PIN_AUDIO, 78125, 10))
  {
    Serial.println("Erreur critique: PWM Pin 7 impossible !");
    while (1)
      ;
  }
  ledcWrite(PIN_AUDIO, 512);

  // Configuration Timer Audio à 22 050 Hz (Core v3)
  audioTimer = timerBegin(1000000);
  timerAttachInterrupt(audioTimer, &onAudioTimer);
  timerAlarm(audioTimer, 1000000 / SAMPLE_RATE, true, 0);

  Serial.println("Synthe actif ! Lecture PWM Pin 7 en cours...");
}

void loop()
{
  // 1. Lecture des potentiomètres (avec valeurs par défaut si non branchés)
  // Note: Si aucun potard n'est branché, analogRead flotte; tu peux fixer des valeurs fixes pour tester
  int rawTempo = analogRead(POT_TEMPO);
  int rawCutoff = analogRead(POT_CUTOFF);
  int rawReso = analogRead(POT_RESO);
  int rawDecay = analogRead(POT_DECAY);
  int rawDrive = analogRead(POT_DRIVE);

  int bpm = map(rawTempo, 0, 4095, 145, 195);
  samplesPerStep = (SAMPLE_RATE * 60) / (bpm * 4);
  vcf_Cutoff = 0.05 + (rawCutoff / 4095.0) * 0.75;
  vcf_Reso = (rawReso / 4095.0) * 0.90;
  env_Decay = 0.9985 + (rawDecay / 4095.0) * 0.0012;
  vca_Drive = 1.0 + (rawDrive / 4095.0) * 3.5;

  // 2. Gestion des boutons (anti-rebond simple)
  static bool lastBtnPat = HIGH, lastBtnBack = HIGH;
  bool btnPat = digitalRead(BTN_PATTERN);
  bool btnBack = digitalRead(BTN_BACKING);

  if (btnPat == LOW && lastBtnPat == HIGH)
  {
    currentPattern = (currentPattern + 1) % 3;
    Serial.print("Pattern change: ");
    Serial.println(currentPattern + 1);
  }
  if (btnBack == LOW && lastBtnBack == HIGH)
  {
    backingEnabled = !backingEnabled;
    Serial.print("Backing: ");
    Serial.println(backingEnabled ? "ON" : "OFF");
  }
  lastBtnPat = btnPat;
  lastBtnBack = btnBack;

  // Configuration PWM Audio
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("Etape 1: PWM...");
  display.display();
  delay(500);

  pinMode(PIN_AUDIO, OUTPUT);
  // Test avec le pilote natif Espressif au lieu de ledcAttach
  ledcAttach(PIN_AUDIO, 40000, 8); // 8 bits (0-255) est 100% supporte par toutes les revisions ESP32-C3
  ledcWrite(PIN_AUDIO, 128);

  display.println("Etape 2: Timer...");
  display.display();
  delay(500);

  // Configuration Timer Audio
  audioTimer = timerBegin(1000000);
  timerAttachInterrupt(audioTimer, &onAudioTimer);
  timerAlarm(audioTimer, 1000000 / SAMPLE_RATE, true, 0);

  display.println("Etape 3: OK !");
  display.display();
  delay(500);
}