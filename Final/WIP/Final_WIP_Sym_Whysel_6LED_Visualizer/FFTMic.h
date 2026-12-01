#pragma once

#include <Arduino.h>
#include "SymFFT.h"

// Class to store data for each mic.
class FFTMic {
public:

  /// CLASS VARIABLES ///
  // Initialization
  int pin;
  char ID;
  int size;
  int sampleRate;

  // Storage
  float* values;

  // Info
  int currentBin;
  float currentFreq;
  float currentVolume;

  /// CONSTRUCTOR ///
  FFTMic(int pin, char ID, int size, int sampleRate)
    : pin(pin), ID(ID), size(size), sampleRate(sampleRate) {
    values = new float[size];
  }

  /// DESTRUCTOR ///
  ~FFTMic() {
    delete[] values;
  }

  /// CLASS FUNCTIONS ///

  // window: 0 = Rect, 1 = Hann, 2 = Hamming
  // SymFFT& creates a pointer to the existing SymFFT instead of a copy
  // Currently KissFFT and SymFFT objects can't be copied due to being too big.
  void process(SymFFT& sfft, int sampleRate, float floor, float ceiling, int window = 0) {

    sfft.setInputADC(values);

    switch (window) {
      case 1:
        sfft.applyWindowHann();
        break;

      case 2:
        sfft.applyWindowHamming();
        break;

      case 0:
        sfft.applyWindowRect();
        break;
    }

    sfft.compute();

    currentBin = sfft.getDominantBinWindowed(floor, ceiling);
    currentFreq = sfft.binToFrequency(currentBin, sampleRate);
    currentVolume = sfft.getMagnitude()[currentBin];
  }

  /// STATIC FUNCTIONS ///
  // "A static function in a class can be used without having an instance of that class."
  // Source: https://www.reddit.com/r/cpp_questions/comments/1bckl04/whats_mean_static_function/
  // So in this case, the static function processes all existing mics at once and stores the results.
  static void getSamples(FFTMic* mics, SymFFT& sfft, int sampleRate, int fftSize, int micCount) {
    // clear the sample array if its already filled
    for (int i = 0; i < fftSize; i++) {
      for (int j = 0; j < micCount; j++) {
        mics[j].values[i] = 0;
      }
    }

    // adhere to sample rate
    unsigned long startMicros = micros();
    unsigned long sampleMicros = (1000000 / sampleRate);

    for (int i = 0; i < fftSize; i++) {

      while (micros() - startMicros < sampleMicros) {
        // do nothing
      }

      startMicros += sampleMicros;

      // populate values arrays
      for (int j = 0; j < micCount; j++) {
        mics[j].values[i] = analogRead(mics[j].pin);
      }
    }
  }

  static void processSamples(FFTMic* mics, SymFFT& sfft, int micCount, float floor, float ceiling, int window) {
    for (int i = 0; i < micCount; i++) {
      mics[i].process(sfft, mics[i].sampleRate, floor, ceiling, window);
    }
  }
};