/*
 --- UNDERWATER VISUALIZER PROTOTYPE ---
      by Sym Whysel

  Six LEDS and 3 Mics that respond to the volume and frequency of sound.
  Direction of the sound is estimated by the loudest two mics.
  The corresponding LED glows blue equal to this volume, and amounts of red or green depending on the frequency.
  The surrounding LEDs glow with less intensity relative to their position from the first.

  Potential future additions:
  - Belt placement and fiber optics
  - Smoother color changing
  - Better color ramp (currently linear from 10-245)
  - Sound adaptivity (instead of A0 to A8)
*/


// library files in <>, local files in ""
#include <FastLED.h>
#include <KISS_FFT_Arduino.h>
#include "SymFFT.h"
#include "FFTMic.h"

/// DEFINITIONS ///
#define NUM_LEDS 6
#define DATA_PIN 1


/// CONSTANTS ///
const int BAUD_NUM = 115200;
const int READ_RESOLUTION = 12;
const int READ_RANGE = 1024;
const int ADC_MIDPOINT = 512;

const int FFT_SIZE = 1024;
const float SAMPLE_RATE = 44100;

const float MIN_FREQ = 27.5;
const float MAX_FREQ = 7040;

const int MIC_PIN_A = 4;
const int MIC_PIN_B = 5;
const int MIC_PIN_C = 6;

const int MIC_COUNT = 3;
const int MIC_ANGLES[3] = { 0, 120, 240 };

// Prevent 0% and 100% brightness
const int COLOR_MIN = 10;
const int COLOR_MAX = 245;

// prevent "overshadowing"
const int RED_MIN = 0;
const int RED_MAX = 230;
const int GREEN_MIN = 0;
const int GREEN_MAX = 230;

/// ARRAYS ///
int led_angles[NUM_LEDS];


/// CONSTRUCTORS ///
SymFFT sfft(FFT_SIZE, READ_RANGE, SAMPLE_RATE);


/// CLASS ARRAYS ///
// Initializing the mics directly into the array allows those mics to be used later on from the array.
FFTMic mics[3] = {
  FFTMic(MIC_PIN_A, 'A', FFT_SIZE, SAMPLE_RATE),
  FFTMic(MIC_PIN_B, 'B', FFT_SIZE, SAMPLE_RATE),
  FFTMic(MIC_PIN_C, 'C', FFT_SIZE, SAMPLE_RATE)
};

CRGB leds[NUM_LEDS];


/// SETUP FUNCTIONS ///
void getLEDAngles() {
  for (int i = 0; i < NUM_LEDS; i++) {
    led_angles[i] = i * (360 / NUM_LEDS);
  }
}


/// ACTION FUNCTIONS ///

void mapLED(CRGB& myLED, FFTMic& myMic, int floorBin, int ceilingBin, int A440Bin, float loss) {
  // the total number of points to be allocated across red, blue, and green 
  int total = 0;

  // the individual values for each color
  int blue = 0;
  int red = 0;
  int green = 0;

  float volume = myMic.currentVolume - (loss);
  float freq_bin = myMic.currentBin;  // we can probably do this with just the bin

  total = mapToColor(volume, 0, FFT_SIZE / 2, COLOR_MIN, COLOR_MAX);

  bool highEnd;
  freq_bin > A440Bin ? highEnd = true : highEnd = false;

  // everything added together should be under 255
  // this will prevent very low and very high frequencies from appearing brighter than central frequencies
  if (highEnd) {
    red = mapToColor(freq_bin, A440Bin, ceilingBin, 0, total);
    blue = total - red;
    green = 0;
  } else {
    // since the color increases the lower the frequency
    // we start with A440 and end with the floor.
    green = mapToColor(freq_bin, A440Bin, floorBin, 0, total);
    blue = total - green;
    red = 0;
  }

  myLED = CRGB(red, green, blue);
}

void mapLEDs() {

  float max1 = 0;
  float max2 = 0;

  int loudest = -1;
  int second_loudest = -1;

  for (int i = 0; i < MIC_COUNT; i++) {
    float myVolume = mics[i].currentVolume;

    if (myVolume > max1) {
      // shift everything down
      max2 = max1;
      second_loudest = loudest;
      max1 = myVolume;
      loudest = i;
    } else if (myVolume > max2) {
      max2 = myVolume;
      second_loudest = i;
    }
  }
  
  if (loudest == -1 || second_loudest == -1) {
    Serial.println("ERROR: Failed to calculate loudest mic.");
    return;
  }

  FFTMic& myMic = mics[loudest];

  // get the midpoint between the first and second loudest volumes of their sum
  float weight = normalize(mics[loudest].currentVolume, mics[second_loudest].currentVolume);

  // find the corresponding angle based on this weight
  int myAngle = lerp(MIC_ANGLES[loudest], MIC_ANGLES[second_loudest], weight);

  // find the LED closest to this angle
  int myLED = -1;
  int difference = 360;
  for (int i = 0; i < NUM_LEDS; i++) {
    int newDiff = abs(led_angles[i] - myAngle);
    if (newDiff < difference) {
      myLED = i;
      difference = newDiff;
    }
  }

  if (myLED == -1) {
    Serial.println("ERROR: Failed to find nearest LED.");
    return;
  }

  // subtract this much each LED step away from the main LED
  float loss = (float)NUM_LEDS / 100;

  // calculate bin range so we don't need to calculate frequency later
  int floorBin = SymFFT::freqToBin(MIN_FREQ, FFT_SIZE, SAMPLE_RATE);
  int ceilingBin = SymFFT::freqToBin(MAX_FREQ, FFT_SIZE, SAMPLE_RATE);
  int A440Bin = SymFFT::freqToBin(440, FFT_SIZE, SAMPLE_RATE);

  bool mappedZero = false;

  for (int i = 0; i < round((float)NUM_LEDS / 2); i++) {

    float currentLoss = loss * i;

    int myLEDPos = loopFwd(myLED, NUM_LEDS, i);
    int myLEDNeg = loopBk(myLED, NUM_LEDS, i);
    
    // map the positive side
    if (myLEDPos != myLED || !mappedZero) {
      if (!mappedZero) mappedZero = true;
      mapLED(leds[myLEDPos], myMic, floorBin, ceilingBin, A440Bin, currentLoss);
    }

    // map the negative side
    if (myLEDNeg != myLED || !mappedZero) {
      if (!mappedZero) mappedZero = true; // weird, this should never run.
      mapLED(leds[myLEDNeg], myMic, floorBin, ceilingBin, A440Bin, loss);
    }
  }

  FastLED.show();
}

/// SYSTEM FUNCTIONS ///
void setup() {
  FastLED.addLeds<WS2812, DATA_PIN>(leds, NUM_LEDS);

  pinMode(MIC_PIN_A, INPUT);
  pinMode(MIC_PIN_B, INPUT);
  pinMode(MIC_PIN_C, INPUT);

  analogReadResolution(READ_RESOLUTION);

  Serial.begin(BAUD_NUM);
  getLEDAngles();
}

void loop() {
  FFTMic::getSamples(mics, sfft, SAMPLE_RATE, FFT_SIZE, MIC_COUNT);

  FFTMic::processSamples(mics, sfft, MIC_COUNT, MIN_FREQ, MAX_FREQ, 1);

  mapLEDs();
}