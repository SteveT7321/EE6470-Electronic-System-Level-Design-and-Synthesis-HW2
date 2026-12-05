#ifndef FILTER_DEF_H_
#define FILTER_DEF_H_

#include <algorithm>

// Mean filter mask (weights sum to MASK_SUM)
const int MASK_X = 3;
const int MASK_Y = 3;
const int MASK_SUM = 10;
const int mask[MASK_Y][MASK_X] = {{1, 1, 1}, {1, 2, 1}, {1, 1, 1}};

// The mean stage needs a 3x3 block of medians and every median needs a 3x3
// block of pixels, so one output pixel depends on a 5x5 block of input pixels.
const int WIN = 5;

// Median of the 3x3 block of `w` whose top-left corner is (top, left).
inline unsigned char median3x3(const unsigned char w[WIN][WIN], int top,
                               int left) {
  unsigned char s[MASK_X * MASK_Y];
  int k = 0;
  for (int v = 0; v < MASK_Y; ++v)
    for (int u = 0; u < MASK_X; ++u)
      s[k++] = w[top + v][left + u];
  std::sort(s, s + MASK_X * MASK_Y);
  return s[(MASK_X * MASK_Y) / 2];
}

// Weighted mean of a 3x3 block of medians.
inline unsigned char mean3x3(const unsigned char m[MASK_Y][MASK_X]) {
  int sum = 0;
  for (int v = 0; v < MASK_Y; ++v)
    for (int u = 0; u < MASK_X; ++u)
      sum += m[v][u] * mask[v][u];
  return (unsigned char)(sum / MASK_SUM);
}

// Latency of one median + mean computation inside the filter (clock cycles)
const int FILTER_LATENCY = 10;

// Filter registers (offsets inside the filter's address range)
//   R_ADDR      write : one pixel {R, G, B, flag}; flag = 1 starts a new
//                       5x5 window (25 pixels follow), flag = 0 shifts the
//                       window right by one column (5 pixels follow)
//   RESULT_ADDR read  : one filtered pixel {R, G, B, 0}
//   CHECK_ADDR  read  : number of results ready to be read
const unsigned int MM_FILTER_R_ADDR = 0x00000000;
const unsigned int MM_FILTER_RESULT_ADDR = 0x00000004;
const unsigned int MM_FILTER_CHECK_ADDR = 0x00000008;

union word {
  int sint;
  unsigned int uint;
  unsigned char uc[4];
};

#endif
