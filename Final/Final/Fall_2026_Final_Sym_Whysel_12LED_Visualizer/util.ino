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

// Vector math!
// source: https://github.com/mahdi943/soundlocalization/blob/master/main.c
double coordsFromVectors(int a, int b, int c) {
  // define polar vectors for each value and corresponding angle in radians
  // (magnitude, angle)

  float angle_b = radians(120);
  float angle_c = radians(240);

  double vector_a[] = { a, 0 };
  double vector_b[] = { b, angle_b };
  double vector_c[] = { c, angle_c };

  // convert polar vectors to cartesian
  // source: https://www.mathsisfun.com/polar-cartesian-coordinates.html
  double cartes_a[] = { vector_a[0] * cos(vector_a[1]), vector_a[0] * sin(vector_a[1]) };
  double cartes_b[] = { vector_b[0] * cos(vector_b[1]), vector_b[0] * sin(vector_b[1]) };
  double cartes_c[] = { vector_c[0] * cos(vector_c[1]), vector_c[0] * sin(vector_c[1]) };

  // add the vectors
  // these become the legs of a triangle
  double result_x = cartes_a[0] + cartes_b[0] + cartes_c[0];
  double result_y = cartes_a[1] + cartes_b[1] + cartes_c[1];

  // we dont need the magnitude here!

  // mahdi943 uses atan2() in their code because it computes arctangent from a pair of coords
  // source: https://cplusplus.com/reference/cmath/atan2/
  return atan2(result_y, result_x) * (180 / PI);
}

int findMaxIndex(float* values, int count) {
  int max_index = -1;
  float max = 0;

  for (int i = 0; i < count; i++) {
    if (values[i] > max) {
      max_index = i;
      max = values[i];
    }
  }

  return max_index;
}