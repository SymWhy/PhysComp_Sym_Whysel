
/// UTILITY FUNCTIONS ///

float mapf(float x, float in_min, float in_max, float out_min, float out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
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