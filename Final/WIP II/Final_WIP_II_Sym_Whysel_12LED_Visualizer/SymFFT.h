#pragma once
// Only install this header once. 
// There seems to be some drama regarding this vs guards
// Like guards is standard but pragma is faster and prevents name collisions if there are duplicates.
// According to the Arduino library writing guide, guards (#ifndef, #define, #endif) is preferred.
// Source: https://docs.arduino.cc/learn/contributions/arduino-creating-library-guide/
// But I don't plan to publish this so I'm using the simpler one for now.

#include <Arduino.h>
#include <KISS_FFT_Arduino.h>

// : is used instead of "extends" to extend an existing class
// here I want to extend KissFFT to include some of my own functions.
// the first SymFFT : KissFFT tells the program we're extending KissFFT
// the second SymFFT(int fftSize) : KissFFT(fftSize) tells the program to pass SymFFT's fftSize to KissFFT
// Source: Gemini & https://stackoverflow.com/questions/16585856/pass-parameter-to-base-class-constructor-while-creating-derived-class-object
class SymFFT : public KissFFT {
  public:

    /// CLASS VARIABLES ///
    int _n;
    float* _mag;
    int range;
    int sampleRate;
    float midpoint;
    float* processed;
    int dominantBin;

    /// CONSTRUCTOR ///
    // the constructor variables are temporary and need to be saved to permanent internal variables
    SymFFT(int fftSize, int range, int sampleRate) : KissFFT(fftSize),
          _n (fftSize), range(range), sampleRate(sampleRate) {
      
      // allocate memory to processed
      processed = new float[_n];

      // get ADC midpoint from read range
      midpoint = range / 2.0f;
    };

    /// DESTRUCTOR ///
    // destructor to de-allocate memory
    // source: https://www.geeksforgeeks.org/cpp/destructors-c/
    ~SymFFT() { delete[] processed; }

    /// CLASS FUNCTIONS ///
    void setInputADC(float* samples) {
      // prevent /0
      if (midpoint == 0.0f) {
        Serial.println("Warning: 0 range");
        return;
      }

      float sum = 0;
      for (int i = 0; i < _n; i++) {
        sum += samples[i];
      }

      // calculate the average
      float offset = sum / _n;

      // subtract the average and normalize over fixed midpoint
      for (int i = 0; i < _n; i++) {
        processed[i] = (samples[i] - offset) / midpoint;
      }

      setInput(processed, _n);

      _mag = getMagnitude();
    }

    // Source: https://github.com/meerzafarnoohani/KISS_FFT/blob/main/src/KISS_FFT_Arduino.h\
    // Just rewrote the dominantBin() function to only sample between the given floor and ceiling frequencies.
    int getDominantBinWindowed(float floor, float ceiling) {

      if (floor > ceiling) {
        Serial.println("ERROR: Floor is greater than Ceiling.");
        return 0;
      }

      int floorBin = freqToBin(floor, _n, sampleRate);
      int ceilingBin = freqToBin(ceiling, _n, sampleRate);

      if (floorBin < 0) floorBin = 1;
      if (ceilingBin > _n / 2) ceilingBin = _n / 2;

      // Note: _mag contains an array of values between 0 and fftSize/2. They may need to be rescaled.
      int peak = floorBin;
        for (int i = floorBin; i <= ceilingBin; ++i) {
            if (_mag[i] > _mag[peak]) peak = i;
        }
      return peak;
    }

    
    /// STATIC FUNCTIONS ///
    // Source: https://github.com/meerzafarnoohani/KISS_FFT/blob/main/src/KISS_FFT_Arduino.h
    // Flipped binToFrequency()
    static int freqToBin(float freq, int fftSize, int sampleRate) {
      int bin = round((freq * fftSize) / sampleRate);
      if (bin < 0) bin = 0;
      if (bin > fftSize / 2) bin = fftSize / 2;
      return bin;
    }
};