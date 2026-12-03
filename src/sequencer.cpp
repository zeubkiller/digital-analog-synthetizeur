#include "sequencer.h"
#include "pins.h"
#include "patch_cables.h"

DRAM_ATTR static const float kInvSampleRate =
    1.0f / static_cast<float>(SAMPLE_RATE);
DRAM_ATTR static const float kPitchCvMinFrequency = 49.00f;
DRAM_ATTR static const float kInvPitchCvFrequencyRange =
    1.0f / (98.00f - kPitchCvMinFrequency);

volatile float cable_Bass_Freq = 43.65f;
volatile float cable_Bass_PitchCV = 0.0f;
volatile bool cable_Bass_Gate = false;
volatile float cable_Backing_Out = 0.0f;
volatile float cable_Kick_Env = 0.0f;
volatile bool patch_Bass_Solo = false;
volatile uint8_t bassMode = BASS_MODE_PUNCH;
volatile bool grooveEnabled = true;
volatile bool cable_Bass_Accent = false;
volatile bool cable_Bass_Slide = false;

volatile int currentPattern = 0;
volatile int currentStep = 0;
volatile bool backingEnabled = true;
volatile unsigned long samplesPerStep = 1850;

static unsigned long clockCounter = 0;
static float kick_Phase = 0.0f, kick_Env = 0.0f;
static float mel_Phase = 0.0f, mel_Env = 0.0f, mel_Freq = 261.63f;
static float slideTargetFrequency = 43.65f;
static float slideTargetPitchCv = 0.0f;
static bool slideActive = false;
static bool previousBassNoteValid = false;

DRAM_ATTR static const float noteFreqs[49] = {
    32.70f, 34.65f, 36.71f, 38.89f, 41.20f, 43.65f, 46.25f, 49.00f, 51.91f, 55.00f, 58.27f, 61.74f,
    65.41f, 69.30f, 73.42f, 77.78f, 82.41f, 87.31f, 92.50f, 98.00f, 103.83f, 110.00f, 116.54f, 123.47f,
    130.81f, 138.59f, 146.83f, 155.56f, 164.81f, 174.61f, 185.00f, 196.00f, 207.65f, 220.00f, 233.08f, 246.94f,
    261.63f, 277.18f, 293.66f, 311.13f, 329.63f, 349.23f, 369.99f, 392.00f, 415.30f, 440.00f, 466.16f, 493.88f,
    523.25f};

// A PWM + RC filter can drive a low-voltage relaxation VCO; a tune pot can
// offset this linear frequency command. This is intentionally not 1 V/octave.
//     {0, 0, 36, 36, 0, 0, 40, 40, 0, 0, 41, 41, 0, 0, 43, 40},

DRAM_ATTR static const uint8_t bassPatterns[3][16] = {
    {0, 0, 36, 36, 0, 0, 40, 40, 0, 0, 41, 41, 0, 0, 43, 40},
    {31, 36, 31, 36, 35, 40, 35, 40, 36, 41, 36, 41, 38, 43, 38, 43},
    {31, 31, 36, 31, 36, 36, 41, 36, 38, 38, 43, 38, 35, 35, 40, 38}};

DRAM_ATTR static const uint8_t bassAccentPatterns[3][16] = {
    {0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0},
    {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0},
    {1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0}};

DRAM_ATTR static const uint8_t bassSlidePatterns[3][16] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1},
    {0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0}};

DRAM_ATTR static const uint8_t melodyPatterns[3][16] = {
    {60, 0, 64, 0, 67, 0, 64, 67, 69, 0, 67, 0, 64, 0, 62, 0},
    {72, 0, 67, 64, 67, 0, 72, 0, 69, 0, 65, 69, 67, 0, 64, 67},
    {60, 64, 67, 72, 67, 64, 60, 0, 65, 69, 72, 69, 67, 64, 62, 67}};

void IRAM_ATTR module_ESP32_SequencerAndBacking()
{
  const int pattern = currentPattern;
  const int stepValue = currentStep;
  const bool backingConfiguredEnabled = backingEnabled;
  const bool soloBass = patch_Bass_Solo;
  const bool groove = grooveEnabled;
  const bool backingIsEnabled = backingConfiguredEnabled && !soloBass;
  const unsigned long stepSamples = samplesPerStep;
  const bool validPattern = pattern >= 0 && pattern < 3;
  const uint8_t step = static_cast<uint8_t>(stepValue) & 15U;
  const unsigned long gateWidth = stepSamples >> 1;

  clockCounter += 1;
  if (clockCounter >= stepSamples)
  {
    clockCounter = 0;

    if (validPattern)
    {
      const uint8_t bNote = bassPatterns[pattern][step];
      if (bNote >= 24 && bNote <= 72)
      {
        const float noteFrequency = noteFreqs[bNote - 24];
        const bool slideStep = groove && bassSlidePatterns[pattern][step] != 0;
        cable_Bass_Accent =
            groove && bassAccentPatterns[pattern][step] != 0;
        cable_Bass_Slide = slideStep;
        if (slideStep && previousBassNoteValid)
        {
          slideTargetFrequency = noteFrequency;
          float pitchCv =
              (noteFrequency - kPitchCvMinFrequency) * kInvPitchCvFrequencyRange;
          if (pitchCv < 0.0f)
            pitchCv = 0.0f;
          else if (pitchCv > 1.0f)
            pitchCv = 1.0f;
          slideTargetPitchCv = pitchCv;
          slideActive = true;
        }
        else
        {
          cable_Bass_Freq = noteFrequency;
          slideTargetFrequency = noteFrequency;
          float pitchCv =
              (noteFrequency - kPitchCvMinFrequency) * kInvPitchCvFrequencyRange;
          if (pitchCv < 0.0f)
            pitchCv = 0.0f;
          else if (pitchCv > 1.0f)
            pitchCv = 1.0f;
          cable_Bass_PitchCV = pitchCv;
          slideTargetPitchCv = pitchCv;
          slideActive = false;
        }
        previousBassNoteValid = true;
        cable_Bass_Gate = true;
      }
      else
      {
        cable_Bass_Gate = false;
        cable_Bass_Accent = false;
        cable_Bass_Slide = false;
        slideActive = false;
        previousBassNoteValid = false;
      }

      if (backingIsEnabled)
      {
        if ((step & 3U) == 0)
        {
          kick_Env = 1.0f;
          kick_Phase = 0.0f;
        }
        const uint8_t mNote = melodyPatterns[pattern][step];
        if (mNote >= 24 && mNote <= 72)
        {
          mel_Freq = noteFreqs[mNote - 24];
          mel_Env = 1.0f;
        }
      }
    }
    else
    {
      cable_Bass_Gate = false;
      cable_Bass_Accent = false;
      cable_Bass_Slide = false;
      slideActive = false;
      previousBassNoteValid = false;
    }
    currentStep = (step + 1U) & 15U;
  }
  else
  {
    if (clockCounter >= gateWidth)
      cable_Bass_Gate = false;
  }

  if (!validPattern)
  {
    cable_Bass_Gate = false;
    cable_Bass_Accent = false;
    cable_Bass_Slide = false;
    slideActive = false;
    previousBassNoteValid = false;
  }

  if (!groove)
  {
    cable_Bass_Accent = false;
    cable_Bass_Slide = false;
    slideActive = false;
  }
  else if (slideActive)
  {
    const float currentFrequency = cable_Bass_Freq;
    const float frequencyDelta = slideTargetFrequency - currentFrequency;
    if (frequencyDelta > -0.05f && frequencyDelta < 0.05f)
    {
      cable_Bass_Freq = slideTargetFrequency;
      cable_Bass_PitchCV = slideTargetPitchCv;
      slideActive = false;
    }
    else
    {
      cable_Bass_Freq = currentFrequency + (frequencyDelta * 0.02f);
      const float currentPitchCv = cable_Bass_PitchCV;
      cable_Bass_PitchCV =
          currentPitchCv + ((slideTargetPitchCv - currentPitchCv) * 0.02f);
    }
  }

  float kickSound = 0.0f;
  float melSound = 0.0f;

  if (backingIsEnabled)
  {
    kick_Env *= 0.9993f;
    if (kick_Env > 0.01f)
    {
      float kFreq = 42.0f + (kick_Env * kick_Env * 120.0f);
      kick_Phase += kFreq * kInvSampleRate;
      if (kick_Phase >= 1.0f)
        kick_Phase -= 1.0f;
      float kWave = (kick_Phase < 0.5f) ? (kick_Phase * 4.0f - 1.0f) : (3.0f - kick_Phase * 4.0f);
      kickSound = kWave * kick_Env * 0.75f;
    }

    mel_Env *= 0.9994f;
    if (mel_Env > 0.01f)
    {
      mel_Phase += mel_Freq * kInvSampleRate;
      if (mel_Phase >= 1.0f)
        mel_Phase -= 1.0f;
      float mWave = (mel_Phase < 0.35f) ? 1.0f : -1.0f;
      melSound = mWave * mel_Env * 0.32f;
    }
  }
  else
  {
    kick_Env = 0.0f;
    mel_Env = 0.0f;
  }
  cable_Kick_Env = kick_Env;
  cable_Backing_Out = kickSound + melSound;
}

#if defined(NATIVE_TESTING)
void sequencer_reset_state_for_test()
{
  clockCounter = 0;
  kick_Phase = 0.0f;
  kick_Env = 0.0f;
  mel_Phase = 0.0f;
  mel_Env = 0.0f;
  mel_Freq = 261.63f;
  slideTargetFrequency = 43.65f;
  slideTargetPitchCv = 0.0f;
  slideActive = false;
  previousBassNoteValid = false;
  cable_Bass_Freq = 43.65f;
  cable_Bass_PitchCV = 0.0f;
  cable_Bass_Gate = false;
  cable_Backing_Out = 0.0f;
  cable_Kick_Env = 0.0f;
  patch_Bass_Solo = false;
  bassMode = BASS_MODE_PUNCH;
  grooveEnabled = true;
  cable_Bass_Accent = false;
  cable_Bass_Slide = false;
  currentPattern = 0;
  currentStep = 0;
  backingEnabled = true;
  samplesPerStep = 1850;
}

void sequencer_force_backing_state_for_test(float kickPhase, float kickEnv,
                                            float melodyPhase, float melodyEnv)
{
  kick_Phase = kickPhase;
  kick_Env = kickEnv;
  mel_Phase = melodyPhase;
  mel_Env = melodyEnv;
}

void sequencer_set_clock_counter_for_test(unsigned long counter)
{
  clockCounter = counter;
}
#endif
