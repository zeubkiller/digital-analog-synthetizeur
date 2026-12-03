#pragma once
#include <Arduino.h>

enum class ScopeCaptureState : uint8_t
{
  WAITING_TRIGGER,
  CAPTURING,
  READY
};

enum BassMode : uint8_t
{
  BASS_MODE_PUNCH = 0,
  BASS_MODE_ACID = 1,
  BASS_MODE_ORGAN = 2
};

// --- Signaux venant de la PARTIE A (ESP32 Séquenceur) ---
extern volatile float cable_Bass_Freq;
extern volatile float cable_Bass_PitchCV;
extern volatile bool cable_Bass_Gate;
extern volatile float cable_Backing_Out;
extern volatile float cable_Kick_Env;
extern volatile bool patch_Bass_Solo;
extern volatile uint8_t bassMode;
extern volatile bool grooveEnabled;
extern volatile bool cable_Bass_Accent;
extern volatile bool cable_Bass_Slide;
extern volatile int8_t scopeCapture[128];
extern volatile bool scopeFrameReady;
extern volatile ScopeCaptureState scopeCaptureState;
void acknowledgeScopeCapture();

// Etat simule de la marge analogique relative: 1.0 = neuve, 0.85 = faible.
extern volatile float supplyHeadroom;

// --- Points de patch de la basse, amplitudes normalisees dans [-1, +1] ---
// VCO -> VCF mixer, sub-oscillateur -> VCF mixer, enveloppe -> VCA.
extern volatile float cable_Bass_VCO;
extern volatile float cable_Bass_Sub;
extern volatile float cable_Bass_OscMix;
extern volatile float cable_Bass_Env;
extern volatile float cable_Bass_Punch;
extern volatile float cable_Bass_FilterEnvelope;
extern volatile float cable_Bass_PitchEnvelope;
extern volatile float cable_Bass_Headroom;
extern volatile uint8_t cable_Bass_ModeSnapshot;
extern volatile bool cable_Bass_AccentSnapshot;
extern volatile float cable_Bass_VCF;
extern volatile float cable_Bass_Final;

// --- Paramètres partagés entre l'interface (UI) et le moteur audio ---
extern volatile int currentPattern;
extern volatile int currentStep;
extern volatile bool backingEnabled;
extern volatile unsigned long samplesPerStep;

extern volatile float vcf_Cutoff;
extern volatile float vcf_Reso;
extern volatile float env_Decay;
extern volatile float vca_Drive;
extern volatile float vca_Makeup;
