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
  int range;

  // Storage
  float* values;
  float* normal_values;

  // Info
  int currentBin;
  float currentFreq;
  float currentVolume;
  float currentPeak = 0.001;

  float lastPeak = 0.001;

  /// CONSTRUCTOR ///
  FFTMic(int pin, char ID, int size, int sampleRate, int range)
    : pin(pin), ID(ID), size(size), sampleRate(sampleRate), range(range) {
    values = new float[size];
    normal_values = new float[size];
  }

  /// DESTRUCTOR ///
  ~FFTMic() {
    delete[] values;
    delete[] normal_values;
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
    currentVolume = sfft.getMagnitude()[currentBin];
    currentFreq = sfft.binToFrequency(currentBin, sampleRate);
  }

  void normalizeValues() {
    for (int i = 0; i < size; i++) {
      normal_values[i] = abs(values[i] - range);
    }
  }

  // requires a full values array to give any meaningful output
  // source: https://www.techtarget.com/whatis/definition/peak-to-peak-pk-pk
  void getPeak() {

    // initialize expected signal values
    // start at the opposite end of the spectrum so the minimum will
    // always be lower than initial min, max higher than initial max.
    float signalMin = range;
    float signalMax = 0;

    for (int i = 0; i < size; i++) {
      float value = values[i];
      if (value < signalMin) signalMin = value;
      if (value > signalMax) signalMax = value;
    }

    // convert to peak amplitude
    // P2P is 2x peak amplitude
    currentPeak = (signalMax - signalMin) * 0.5;
  }


  float getOffset() {
    float sum = 0;
    for (int i = 0; i < size; i++) {
      sum += values[i];
    }
    return size > 0 ? sum / size : sum / 0.001;
  }

  /// STATIC FUNCTIONS ///
  // "A static function in a class can be used without having an instance of that class."
  // Source: https://www.reddit.com/r/cpp_questions/comments/1bckl04/whats_mean_static_function/
  // So in this case, the static function processes all existing mics at once and stores the results.
  static void getSamples(FFTMic* mics, SymFFT& sfft, int sampleRate, int fftSize, int micCount) {

    for (int i = 0; i < micCount; i++) {
      mics[i].lastPeak = mics[i].currentPeak;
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

    // convert back to AC and process  
    for (int j = 0; j < micCount; j++) {
      int midpoint = mics[j].range / 2;

      for (int i = 0; i < sfft._n; i++) {
          // the last value is either the previous value in values[], or 0
        int lastVal = (i != 0) ? abs((mics[j].values[i - 1]) - midpoint) : 0;
        mics[j].values[i] = smooth(abs(mics[j].values[i] - midpoint), lastVal, 0.2);
      }
      mics[j].normalizeValues();
    }        
  }

  static float smooth(float next, float last, float weight) {
    // source: MegunoLink https://www.megunolink.com/articles/coding/3-methods-filter-noisy-arduino-measurements/
    return ((weight * next) + (1 - weight) * last);
  } 
};