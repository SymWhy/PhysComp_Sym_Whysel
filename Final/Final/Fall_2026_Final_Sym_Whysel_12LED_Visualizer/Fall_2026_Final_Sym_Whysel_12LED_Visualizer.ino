/*
 --- UNDERWATER VISUALIZER ---
      by Sym Whysel

  12 LEDS and 3 Mics that respond to the volume and frequency of sound.
  Direction of the sound is estimated by the loudest two mics.
  The corresponding LED glows blue equal to this volume, and amounts of red or green depending on the frequency.
  The surrounding LEDs glow with less intensity relative to their position from the first.

  Current bugs:
  - Limited, unstable responsiveness
  - One mic broken or disconnected
  - Seems to favor green or lower frequencies

  Potential future additions:
  - Sandpaper on fibers
  - Overskirt
  - Conductive tape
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
#define NUM_LEDS 12
#define DATA_PIN 10


/// CONSTANTS ///
const int BAUD_NUM = 115200;
const int READ_RESOLUTION = 10;
const int READ_RANGE = 1024;
const int ADC_MIDPOINT = 512;

const int FFT_SIZE = 128;
const float SAMPLE_RATE = 44100;

const float A440 = 69; // midi number

const float MIN_FREQ = 27.5;
const float MAX_FREQ = 7040;

const int VOL_THRESH = 80; // only look at jumps over this number, should be < ADC_MIDPOINT

const int MIN_VOL = 0; // only measuring volume between this and MAX_VOL
const int MAX_VOL = 128;

const int MIC_PIN_A = A2;
const int MIC_PIN_B = A1;
const int MIC_PIN_C = A0;

const int MIC_COUNT = 3;
const int MIC_ANGLES[3] = { 0, 120, 240 };

// Prevent 0% and 100% brightness
const int COLOR_MIN = 25;
const int COLOR_MAX = 255;

const int COLOR_GREY = 25;

const float COLOR_BLEND = 0.8;
const float COLOR_FADE = 0.05;

/// VARIABLES ///
int last_loudest;
float last_loudest_peak;

int floorMidi;
int ceilingMidi;

/// ARRAYS ///
int led_angles[NUM_LEDS];
float last_peaks[3] = { 0, 0, 0 };

/// CONSTRUCTORS ///
SymFFT sfft(FFT_SIZE, READ_RANGE, SAMPLE_RATE);


/// CLASS ARRAYS ///
// Initializing the mics directly into the array allows those mics to be used later on from the array.
FFTMic mics[3] = {
  FFTMic(MIC_PIN_A, 'A', FFT_SIZE, SAMPLE_RATE, ADC_MIDPOINT),
  FFTMic(MIC_PIN_B, 'B', FFT_SIZE, SAMPLE_RATE, ADC_MIDPOINT),
  FFTMic(MIC_PIN_C, 'C', FFT_SIZE, SAMPLE_RATE, ADC_MIDPOINT)
};

CRGB leds[NUM_LEDS];


/// SETUP FUNCTIONS ///
void getLEDAngles() {
  for (int i = 0; i < NUM_LEDS; i++) {
    led_angles[i] = i * (360 / NUM_LEDS);
  }
}


/// ACTION FUNCTIONS ///
void mapLED(CRGB& myLED, FFTMic& myMic, float loss, bool above_thresh) {
  // the individual values for each color
  int blue = COLOR_GREY;
  int red = COLOR_GREY;
  int green = COLOR_GREY;

  int totalPoints = COLOR_MAX;

  float currentPeak = myMic.currentPeak;
  float lastPeak = myMic.lastPeak;

  float diff = 0;
  
  if (currentPeak > lastPeak) {
    diff = currentPeak - lastPeak;
  }

  // scale difference by loss
  diff *= loss;

  // float freq_bin = myMic.currentBin;  // we can probably do this with just the bin
  float midi_num = getMidi(myMic.currentFreq);

  // int total = mapToColor(diff, MIN_VOL, MAX_VOL, COLOR_MIN, COLOR_MAX);

  if (above_thresh) {

    bool highEnd;
    midi_num > A440 ? highEnd = true : highEnd = false;

    // everything added together should be under 255
    // this will prevent very low and very high frequencies from appearing brighter than central frequencies
    if (highEnd) {
      red = mapToColor(midi_num, A440, ceilingMidi, COLOR_MIN, COLOR_MAX);
      blue = COLOR_MAX - red;
      green = 0;


    } else {
      // since the color increases the lower the frequency
      // we start with A440 and end with the floor.
      green = mapToColor(midi_num, A440, floorMidi, COLOR_MIN, COLOR_MAX);
      blue = COLOR_MAX - green;
      red = 0;
    }
      red = lerp(myLED.r, red, COLOR_BLEND);
      green = lerp(myLED.g, green, COLOR_BLEND);
      blue = lerp(myLED.b, blue, COLOR_BLEND);
  } else {
      red = lerp(myLED.r, red, COLOR_FADE);
      green = lerp(myLED.g, green, COLOR_FADE);
      blue = lerp(myLED.b, blue, COLOR_FADE);
  }

  // apply desaturation below minimum volume
  // if (myMic.currentVolume <= VOL_FLOOR) {
  //   float amount = mapf(volume, 0, VOL_FLOOR, 0, 1);
  //   CRGB tempRGB = desaturate(red, green, blue, amount);

  //   red = tempRGB.r;
  //   green = tempRGB.g;
  //   blue = tempRGB.b;
  // }

  myLED = CRGB(red, green, blue);
}

void mapLEDs() {

  bool above_thresh = last_loudest_peak >= VOL_THRESH;

  if (above_thresh) Serial.printf("Peak of %f detected on Mic %i.\n", last_loudest_peak, last_loudest);

  float myAngle = coordsFromVectors(mics[0].currentPeak, mics[1].currentPeak, mics[2].currentPeak);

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
  float loss = 1 / (NUM_LEDS * 0.5);

  bool mappedZero = false;

  for (int i = 0; i < (NUM_LEDS * 0.5) + 1; i++) {

    float currentLoss = 1 - (loss * i);

    int myLEDPos = loopFwd(myLED, NUM_LEDS, i);
    int myLEDNeg = loopBk(myLED, NUM_LEDS, i);

    // map the positive side
    if (myLEDPos != myLED || !mappedZero) {
      if (!mappedZero) mappedZero = true;
      mapLED(leds[myLEDPos], mics[last_loudest], currentLoss, above_thresh);
    }

    // map the negative side
    if (myLEDNeg != myLED || !mappedZero) {
      if (!mappedZero) mappedZero = true;  // weird, this should never run.
      mapLED(leds[myLEDNeg], mics[last_loudest], currentLoss, above_thresh);
    }
  }

  // Serial.printf("MIC: %i VOL: %f  R: %i  G: %i  B: %i\n", last_loudest, mics[last_loudest].currentPeak, leds[myLED].r, leds[myLED].g, leds[myLED].b);
  FastLED.show();
}

/// SYSTEM FUNCTIONS ///
void setup() {
  FastLED.addLeds<WS2812, DATA_PIN>(leds, NUM_LEDS);

  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGB(COLOR_GREY, COLOR_GREY, COLOR_GREY);
  }

  pinMode(MIC_PIN_A, INPUT);
  pinMode(MIC_PIN_B, INPUT);
  pinMode(MIC_PIN_C, INPUT);

  analogReadResolution(READ_RESOLUTION);

  floorMidi = getMidi(MIN_FREQ);
  ceilingMidi = getMidi(MAX_FREQ);

  Serial.begin(BAUD_NUM);
  getLEDAngles();
}

void loop() {
  FFTMic::getSamples(mics, sfft, SAMPLE_RATE, FFT_SIZE, MIC_COUNT);

  for (int i = 0; i < MIC_COUNT; i++) {
    mics[i].getPeak();
  }

  last_peaks[0] = mics[0].lastPeak;
  last_peaks[1] = mics[1].lastPeak;
  last_peaks[2] = mics[2].lastPeak;

  last_loudest = findMaxIndex(last_peaks, MIC_COUNT);
  last_loudest_peak = mics[last_loudest].lastPeak;

  mics[last_loudest].process(sfft, SAMPLE_RATE, MIN_FREQ, MAX_FREQ, 1);

  mapLEDs();

  for (int i = 0; i < MIC_COUNT; i++) {
    mics[i].lastPeak = mics[i].currentPeak;
  }
}