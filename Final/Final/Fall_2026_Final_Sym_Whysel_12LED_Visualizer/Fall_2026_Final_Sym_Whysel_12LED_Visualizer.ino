/*
 --- THALASSOPHONIA: Underwater Visualizer Skirt ---
      by Sym Whysel

  12 LEDS and 3 Mics that respond to the relative amplitude and frequency of sound.
  The skirt listens for sudden increases in volume, such as a loud clap, a voice, or the splash of prey.
  The angle of the sound is estimated from the sound levels of all three mics.
  The corresponding LED, and those surrounding it, light up in a wave of color.
  This color is determined by the frequency of the sound.
      Green -> Low
      Blue -> Mid
      Red -> High

  Sources:
  https://tool-box.net/en/emb/led-gamma-lut-generator
  https://www.techtarget.com/whatis/definition/peak-to-peak-pk-pk
  https://www.reddit.com/r/cpp_questions/comments/1bckl04/whats_mean_static_function/
  https://www.megunolink.com/articles/coding/3-methods-filter-noisy-arduino-measurements/
  https://docs.arduino.cc/learn/contributions/arduino-creating-library-guide/
  https://stackoverflow.com/questions/16585856/pass-parameter-to-base-class-constructor-while-creating-derived-class-object
  https://www.geeksforgeeks.org/cpp/destructors-c/
  https://github.com/meerzafarnoohani/KISS_FFT/blob/main/src/KISS_FFT_Arduino.h
  https://www.phys.unsw.edu.au/jw/notes.html
  https://dev.to/avocoaster/how-to-wrap-around-a-range-of-numbers-with-the-modulo-cdo
  https://stackoverflow.com/questions/70966873/algorithm-to-desaturate-rgb-color
  https://github.com/mahdi943/soundlocalization/blob/master/main.c
  https://www.mathsisfun.com/polar-cartesian-coordinates.html
  https://cplusplus.com/reference/cmath/atan2/
  Google & Google Gemini for research
  Github Copilot to catch really really dumb errors that my ADHD missed.
  Class notes & Prof. Pokorny. Thanks, Ian!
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

const float A440 = 69;  // midi number

// const float MIN_FREQ = 27.5;
// const float MAX_FREQ = 7040;

// random voice values from google
const float MIN_FREQ = 300;
const float MAX_FREQ = 3400;

const int VOL_THRESH = 25;  // only look at jumps over this number, should be < ADC_MIDPOINT

const int MIN_VOL = 0;  // only measuring volume between this and MAX_VOL
const int MAX_VOL = 512;

const int MIC_PIN_A = A2;
const int MIC_PIN_B = A1;
const int MIC_PIN_C = A0;

const int MIC_COUNT = 3;
const int MIC_ANGLES[3] = { 0, 120, 240 };

// source: https://tool-box.net/en/emb/led-gamma-lut-generator
const float GAMMA[3] { 0, 0.10, 0.43 };

// Prevent 0% and 100% brightness
const int COLOR_MIN = 99;
const int COLOR_MAX = 255;

const int COLOR_GREY = 33;

const float COLOR_BLEND = 0.95;
const float COLOR_FADE = 0.1;
const float COLOR_REACH = 3;

/// VARIABLES ///
int loudest;
float loudest_peak;

int floorMidi;
int ceilingMidi;

bool mapping = false;
bool hasPeaked = false;
bool isWaiting = false;

long waitTimer;
long waitTime = 100; // time in ms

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
void mapLED(CRGB& myLED, FFTMic& myMic, float loss) {
  // the individual values for each color
  int blue = COLOR_GREY;
  int red = COLOR_GREY;
  int green = COLOR_GREY;

  int totalPoints = COLOR_MAX;

  float currentPeak = myMic.currentPeak;
  float lastPeak = myMic.lastPeak;

  // float freq_bin = myMic.currentBin;  // we can probably do this with just the bin
  float midi_num = getMidi(myMic.currentFreq);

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
  red = lerp(myLED.r, red, COLOR_BLEND - loss);
  green = lerp(myLED.g, green, COLOR_BLEND - loss);
  blue = lerp(myLED.b, blue, COLOR_BLEND - loss);

  myLED = CRGB(red, green, blue);
}

void mapGrey(CRGB& myLED) {
  int r = myLED.r;
  int g = myLED.g;
  int b = myLED.b;

  r = lerp(r, COLOR_GREY, COLOR_FADE);
  g = lerp(g, COLOR_GREY, COLOR_FADE);
  b = lerp(b, COLOR_GREY, COLOR_FADE);

  myLED = CRGB(r, g, b);
}

void mapLEDs() {

  float myAngle = 0;

  if (hasPeaked && !isWaiting) {
    Serial.printf("Peak of %f detected on Mic %i.\n", loudest_peak, loudest);

    float a = mics[0].currentPeak;
    float b = mics[1].currentPeak;
    float c = mics[2].currentPeak;

    // calculate the angle of the sound
    myAngle = coordsFromVectors(a, b, c);
    Serial.printf("Angle: %f | A: %f  B: %f  C:%f\n", myAngle, a, b, c);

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
    float loss = 1 / COLOR_REACH;

    bool mappedZero = false;

    for (int i = 0; i < COLOR_REACH; i++) {

      float currentLoss = loss * i;

      int myLEDPos = loopFwd(myLED, NUM_LEDS, i);
      int myLEDNeg = loopBk(myLED, NUM_LEDS, i);

      // map the positive side
      if (myLEDPos != myLED || !mappedZero) {
        if (!mappedZero) mappedZero = true;
        mapLED(leds[myLEDPos], mics[loudest], GAMMA[i]);
      }

      // map the negative side
      if (myLEDNeg != myLED || !mappedZero) {
        if (!mappedZero) mappedZero = true;  // weird, this should never run.
        mapLED(leds[myLEDNeg], mics[loudest], GAMMA[i]);
      }
    }
    hasPeaked = false;
    isWaiting = true;

  } else {
      // if we havent peaked yet, fade to grey
      for (int i = 0; i < NUM_LEDS; i++) {
        mapGrey(leds[i]);
      }
    }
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

  // stop waiting when enough time has passed
  if (isWaiting && millis() - waitTimer >= waitTime) {
    isWaiting = false;
  }

  // Get samples and peaks
  FFTMic::getSamples(mics, sfft, SAMPLE_RATE, FFT_SIZE, MIC_COUNT);

  for (int i = 0; i < MIC_COUNT; i++) {
    mics[i].normalizeData();
    mics[i].getPeak();
  }

  // Store current peak in a variable
  last_peaks[0] = mics[0].currentPeak;
  last_peaks[1] = mics[1].currentPeak;
  last_peaks[2] = mics[2].currentPeak;

  // Of these peaks, find the mic associated with whichever is loudest
  // Also record its peak so we dont need to fetch later
  loudest = findMaxIndex(last_peaks, MIC_COUNT);
  loudest_peak = mics[loudest].currentPeak;

  if (hasPeaked == false && mics[loudest].currentPeak - mics[loudest].lastPeak > VOL_THRESH) {
    hasPeaked = true;
    // Get the frequency for only the loudest mic
    mics[loudest].process(sfft, SAMPLE_RATE, MIN_FREQ, MAX_FREQ, 1);
  }

  if (mics[loudest].currentFreq > MAX_FREQ || mics[loudest].currentFreq < MIN_FREQ) hasPeaked = false;


  // Map the location, volume, and freq to the LED chain
  mapLEDs();

  // update lastPeak
  for (int i = 0; i < MIC_COUNT; i++) {
    mics[i].lastPeak = mics[i].currentPeak;
  }
}