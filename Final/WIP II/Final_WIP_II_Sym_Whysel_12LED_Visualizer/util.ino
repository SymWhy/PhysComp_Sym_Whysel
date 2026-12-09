#include <FastLED.h>

/// UTILITY FUNCTIONS ///

float mapf(float x, float in_min, float in_max, float out_min, float out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// should get a number between 21(A0) and 117(A8)
// source: https://www.phys.unsw.edu.au/jw/notes.html
float getMidi(float note) {
  return 12 * log2(note/440) + 69;
}

// Source: https://rontersound.com/audio-tools-for-musicians/samples-to-milliseconds-calculator/
float HzToUS(float hertz) {
  return 1000000.0f / hertz;
}


int smoothInt(int raw, int lastRaw) {
  return (lastRaw * 0.9) + (raw * 0.1);
}

// normalize is value / sum of values
float normalize(float a, float b) {
  a = max(a, 0.001);
  b = max(b, 0.001);
  return (a / (a + b));
}

// source: https://dev.to/avocoaster/how-to-wrap-around-a-range-of-numbers-with-the-modulo-cdo
int loopFwd(int index, int rangeLength, int incrementAmount) {
  return (index + rangeLength + incrementAmount) % rangeLength;
}

int loopBk(int index, int rangeLength, int decrementAmount) {
  return (index + rangeLength - decrementAmount) % rangeLength;
}

uint8_t mapToColor(int input, int input_min, int input_max, int color_min, int color_max) {
  int mapped = map(input, input_min, input_max, color_min, color_max);
  mapped = constrain(mapped, color_min, color_max);
  return mapped;
}

// source: https://stackoverflow.com/questions/70966873/algorithm-to-desaturate-rgb-color
CRGB desaturate(uint8_t r, uint8_t g, uint8_t b, float amt) {
  int grey = (r + g + b) / 3;

  int dR = grey - r;
  int dG = grey - g;
  int dB = grey - b;

  r += dR * (1 - amt);
  g += dG * (1 - amt);
  b += dB * (1 - amt);

  return CRGB(r, g, b);
}