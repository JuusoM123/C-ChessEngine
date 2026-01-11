#include "Search.h"
#include "Evaluation.h"
#include <iostream>
#include <algorithm>
#include <array>
#include <cmath>

#ifndef ENABLE_ROOT_CHECK_EXTENSION
#define ENABLE_ROOT_CHECK_EXTENSION 1
#endif

#ifndef ENABLE_GIVESCHECK_EXTENSION
#define ENABLE_GIVESCHECK_EXTENSION 1
#endif

#ifndef ENABLE_QUIET_CHECKS_QSEARCH
#define ENABLE_QUIET_CHECKS_QSEARCH 0 // Disabled by default due to performance impact
#endif

static constexpr int INF = 1000000000;
static constexpr int MATE_THRESHOLD = 900000000;
int historyTable[2][64][64];
static constexpr int HISTORY_MAX = 16384; 

// LMR Table: indexed by [depth][moveIndex] NOT USED !!!!!
static constexpr int lmrTable[64][64] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2},
    {0, 0, 1, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3},
    {0, 0, 1, 2, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4},
    {0, 0, 1, 2, 3, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5},
    {0, 0, 1, 2, 3, 4, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 1, 2, 3, 4, 5, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 7, 7, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 8, 8, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 9, 9, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 11, 11, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 12, 12, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 13, 13, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 15, 15, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 16, 16, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 17, 17, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 18, 18, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 19, 19, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 20, 20, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 21, 21, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 22, 22, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 23, 23, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 24, 24, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 25, 25, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 26, 26, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 27, 27, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 28, 28, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 29, 29, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 30, 30, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 31, 31, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 32, 32, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 33, 33, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 34, 34, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 35, 35, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 36, 36, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37, 37},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 37, 37, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 38, 38, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39, 39},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 39, 39, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 40, 40, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 41, 41, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 42, 42, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 43, 43, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 44, 44, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 45, 45, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 46, 46, 47, 47, 47, 47, 47, 47, 47, 47, 47, 47, 47, 47, 47, 47},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 47, 47, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 48, 48, 49, 49, 49, 49, 49, 49, 49, 49, 49, 49, 49, 49},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 49, 49, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 50, 50, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51},
    {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 51, 51, 52, 52, 52, 52, 52, 52, 52, 52, 52}
}; 

static inline int toTTScore(int score, int ply)
{
    if (score > MATE_THRESHOLD) return score + ply;
    if (score < -MATE_THRESHOLD) return score - ply;
    return score;
}

static inline int fromTTScore(int score, int ply)
{
    if (score > MATE_THRESHOLD) return score - ply;
    if (score < -MATE_THRESHOLD) return score + ply;
    return score;
}

static inline int kingSquare(Board& board)
{
    if (board.getSideToMove() == WHITE) {
        if (board.bitboards.whiteKing) return board.getLSB(board.bitboards.whiteKing);
    } else {
        if (board.bitboards.blackKing) return board.getLSB(board.bitboards.blackKing);
    }
    return -1;
}

static inline bool isInCheck(Board& board)
{
    int ks = kingSquare(board);
    if (ks == -1) return false;
    int attacker = (board.getSideToMove() == WHITE) ? BLACK : WHITE;
    return board.isSquareAttacked(ks, attacker);
}

static int repetitionScore(Board &board)
{
    int s = Evaluation::evaluate(board);
    if (board.getSideToMove() == BLACK) s = -s;

    int base = 40;
    int scaled = std::min(120, std::max(base, std::abs(s) / 6));

    if (s > base) return -scaled;
    if (s < -base) return scaled;
    return 0;
}

void Search::sortMoves(Board &board, Board::MoveList &moves, int ply, Move ttMove)
{
    // We can still use a full sort here for QSearch/Root, 
    // but we use the updated scoreMove that prioritizes ttMove.
    struct ScoredMove {
        Move move;
        int score;
    };

    std::array<ScoredMove, 256> scored;
    for (int i = 0; i < moves.count; i++) {
        scored[i].move = moves.moves[i];
        scored[i].score = scoreMove(board, moves.moves[i], ply, ttMove);
    }

    std::sort(scored.begin(), scored.begin() + moves.count,
        [](const ScoredMove& a, const ScoredMove& b) { return a.score > b.score; });

    for (int i = 0; i < moves.count; i++) {
        moves.moves[i] = scored[i].move;
    }
}

int Search::scoreMove(Board &board, Move move, int ply, Move ttMove)
{
    if (move == ttMove) return 2000000000; // Absolute priority
    int score = 0;
    int flag = board.getFlag(move);

    static constexpr int pieceValue[12] = {
        100, 300, 300, 500, 900, 10000,
        100, 300, 300, 500, 900, 10000
    };
    int target = board.getTarget(move);
    int source = board.getSource(move);
    if (flag == CAPTURE || flag == EN_PASSANT || flag == PROMOTION_CAPTURE) {
        int victimVal = 100;
        if (flag != EN_PASSANT) {
            int victimPiece = board.Mailbox[target];
            victimVal = (victimPiece >= 0) ? pieceValue[victimPiece] : 0;
        }

        int attackerPiece = board.Mailbox[source];
        int attackerVal = (attackerPiece >= 0) ? pieceValue[attackerPiece] : 0;

        // MVV-LVA: prioritize high-value victims, prefer low-value attackers
        score = victimVal * 100 - attackerVal;
    }

    if (move == killerMoves[ply][0]) return 90000;
    if (move == killerMoves[ply][1]) return 80000;

    if (flag == PROMOTION || flag == PROMOTION_CAPTURE) {
        score += 20000;
    }
    if (score == 0) {
        int side = board.getSideToMove();
        // Use history heuristic for all other quiet moves
        int hscore = historyTable[side][source][target];
        score = hscore + HISTORY_MAX;
    }

#if ENABLE_ROOT_REPETITION_AVOID
    // Root-only repetition demotion: avoid cycling when clearly winning.
    if (ply == 0) {
        board.makeMove(move);
        bool repeats = board.isRepetition();
        if (repeats) {
            int s = Evaluation::evaluate(board);
            if (board.getSideToMove() == BLACK) s = -s; // from opponent's perspective
            int sRoot = -s; // convert to root mover perspective
            constexpr int ROOT_WIN_THRESH_CP = 120;   // only demote if clearly winning
            constexpr int ROOT_REP_DEMOTE_SCORE = 3000; // ordering units, noticeable for quiets
            if (sRoot > ROOT_WIN_THRESH_CP) {
                score -= ROOT_REP_DEMOTE_SCORE;
            }
        }
        board.unMakeMove(move);
    }
#endif
    return score;
}

void Search::checkTime() {
    if (timeLimit > 0 && !stop.load(std::memory_order_relaxed)) {
        if ((localNodes & 2047) == 0) {
            auto now = std::chrono::high_resolution_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count();
            if (elapsed >= timeLimit) {
                stop.store(true, std::memory_order_relaxed);
            }
        }
    }
}

Move Search::search(Board &board, int maxDepth, int timeLimitMs)
{
    clearKillers();
    clearHistory();
    Move bestMove = 0;
    localNodes = 0;
    startTime = std::chrono::high_resolution_clock::now();
    timeLimit = timeLimitMs;
    // stop = false; // Managed by caller

    int prevScore = 0;

    for (int depth = 1; depth <= maxDepth; depth++) {
        int bestScore = -INF;
        Move currentBestMove = 0;
        int ply = 0;

        // Aspiration window around previous iteration score.
        int aspirationAlpha = -INF;
        int aspirationBeta = INF;
        if (depth >= 4) {
            constexpr int ASP_WINDOW = 35; // centipawns
            aspirationAlpha = prevScore - ASP_WINDOW;
            aspirationBeta = prevScore + ASP_WINDOW;
        }

        // Search this depth; if aspiration fails, redo once with full window.
        for (int attempt = 0; attempt < 2; attempt++) {
            int alpha = (attempt == 0) ? aspirationAlpha : -INF;
            int beta = (attempt == 0) ? aspirationBeta : INF;
            int rootAlpha = alpha;

            bestScore = -INF;
            currentBestMove = 0;

            Board::MoveList moves = board.getLegalMoves(board.generateMoves());
            sortMoves(board, moves, ply, bestMove);
            if (moves.count == 0) {
                // No legal moves: checkmate/stalemate. Do not signal a global stop.
                // Signaling the shared stop flag here allows a helper thread to
                // abort the main search and can lead to a spurious bestmove 0000.
                break;
            }

            for (int i = 0; i < moves.count; i++)
            {
                Move m = moves.moves[i];
                board.makeMove(m);
                localNodes++;
                globalNodes.fetch_add(1, std::memory_order_relaxed);

                int score;
                if (i == 0) {
                    // Root is always PV
                    score = -alphaBeta(board, -beta, -rootAlpha, depth - 1, ply + 1, true);
                } else {
                    // Root PVS: null-window first, then re-search if it improves alpha
                    // Non-first moves at root are NOT PV initially
                    score = -alphaBeta(board, -rootAlpha - 1, -rootAlpha, depth - 1, ply + 1, false);
                    if (score > rootAlpha) {
                        // Re-search as PV if it beat alpha
                        score = -alphaBeta(board, -beta, -rootAlpha, depth - 1, ply + 1, true);
                    }
                }

                board.unMakeMove(m);

                if (stop.load(std::memory_order_relaxed)) break;

                if (score > bestScore) {
                    bestScore = score;
                    currentBestMove = m;
                }
                if (score > rootAlpha) {
                    rootAlpha = score;
                }
                if (rootAlpha >= beta) {
                    break;
                }
            }

            if (stop.load(std::memory_order_relaxed)) break;

            // Aspiration failed? Retry once with full window.
            if (attempt == 0 && depth >= 4 && (bestScore <= alpha || bestScore >= beta)) {
                continue;
            }
            break;
        }

        if (stop.load(std::memory_order_relaxed)) break;

        bestMove = currentBestMove;
        prevScore = bestScore;
        
        tt.store(board.getHash(), bestScore, depth, TranspositionTable::EXACT, bestMove);
        
        auto now = std::chrono::high_resolution_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count();
        
        if (!silent) {
            std::cout << "info depth " << depth << " score";
            if (bestScore > MATE_THRESHOLD) {
                int plies = INF - bestScore;
                int movesToMate = (plies + 1) / 2;
                std::cout << " mate " << movesToMate;
            } else if (bestScore < -MATE_THRESHOLD) {
                int plies = INF + bestScore; // bestScore is negative
                int movesToMate = (plies + 1) / 2;
                if (movesToMate == 0) std::cout << " mate 0";
                else std::cout << " mate " << -movesToMate;
            } else {
                std::cout << " cp " << bestScore;
            }
            std::cout << " nodes " << globalNodes.load(std::memory_order_relaxed) << " time " << elapsed << std::endl;
        }

           if (timeLimit > 0 && elapsed > timeLimit / 2) {
             break;
        }
    }
    
    return bestMove;
}

int Search::alphaBeta(Board &board, int alpha, int beta, int depth, int ply, bool isPvNode)
{
    checkTime();
    if (stop.load(std::memory_order_relaxed)) return 0;

    localNodes++;
    globalNodes.fetch_add(1, std::memory_order_relaxed);

    // 2. TRANSPOSITION TABLE (TT) PROBE
    Move ttMove = 0;
    int ttScore = 0;

    // 3. REPETITION CHECK has to be made before TT probe to avoid draws in winning positions.
    if (ply > 0 && board.isRepetition()) {
        return repetitionScore(board);
    }

    // Yritetään hakea asema taulukosta
    if (tt.probe(board.getHash(), depth, alpha, beta, ttScore, ttMove)) {
        return fromTTScore(ttScore, ply);
    }

    if (depth == 0)
    {
        return quiescence(board, alpha, beta, ply);
    }

    bool inCheck = isInCheck(board);

#if ENABLE_ROOT_CHECK_EXTENSION
    // Limited check extension: checks are forcing and can cause depth-parity issues.
    // Extend only near the root to keep it fast.
    if (inCheck && depth >= 2 && ply < 4) {
        depth += 1;
    }
#endif
    //Static Null Move Pruning (Reverse Futility Pruning)
    if (!inCheck && depth <= 5) {
        int margin = 75 * depth; // Scalable margin
        int eval = Evaluation::evaluate(board);
        if (board.getSideToMove() == BLACK) eval = -eval;

        if (eval - margin >= beta) {
            return eval - margin; // Fail high
        }
    }
    if (!inCheck && depth >= 3 && ply > 0 && board.hasNonPawnMaterial(board.getSideToMove())) {
        if (Evaluation::evaluate(board) >= beta) {
            board.makeNullMove();
            // Search with a reduced window and reduced depth (R=2 or 3)
            int score = -alphaBeta(board, -beta, -beta + 1, depth - 1 - 2, ply + 1, false);
            board.unMakeNullMove();

            if (score >= beta) {
                return beta; // Prune this branch!
            }
        }
    }

    Board::MoveList moves = board.getLegalMoves(board.generateMoves());

    if (moves.count == 0)
    {
        // No legal moves: checkmate if in check, otherwise stalemate
        return inCheck ? (-INF + ply) : 0;
    }

    int originalAlpha = alpha;
    Move localBestMove = 0;
    int moveScores[256];
    for (int i = 0; i < moves.count; i++) {
        moveScores[i] = scoreMove(board, moves.moves[i], ply, ttMove);
    }
    for (int i = 0; i < moves.count; i++)
    {
        // Pick the best remaining move
        for (int j = i + 1; j < moves.count; j++) {
            if (moveScores[j] > moveScores[i]) {
                std::swap(moveScores[i], moveScores[j]);
                std::swap(moves.moves[i], moves.moves[j]);
            }
        }
        
        Move m = moves.moves[i];
        // --- END SELECTION SORT ---
        int side = board.getSideToMove();
        board.makeMove(m);

        // If this move gives check, extend slightly near the leaf.
        // Only compute this when depth is low to keep it cheap.
        // (After makeMove, sideToMove has flipped, so isInCheck(board) means the opponent is in check.)
        bool givesCheck = false;
        if (depth <= 3) {
            givesCheck = isInCheck(board);
        }

        int flag = board.getFlag(m);
        bool isCapture = (flag == CAPTURE || flag == EN_PASSANT || flag == PROMOTION_CAPTURE);
        bool isPromotion = (flag == PROMOTION || flag == PROMOTION_CAPTURE);

        int newDepth = depth - 1;

    #if ENABLE_GIVESCHECK_EXTENSION
        if (givesCheck && newDepth >= 1 && newDepth <= 2) {
            newDepth += 1;
        }
    #endif

        int reducedDepth = newDepth;
        // Late Move Reduction with original formula - more conservative and well-tested
        if (depth >= 3 && i >= 1 && !isCapture && !isPromotion && !inCheck) {
            // Original logarithmic reduction - more suitable for this engine
            int reduction = (int)(0.5 + log(depth) * log(i) / 2.0);
            
            // Get history score and adjust
            int histScore = historyTable[side][board.getSource(m)][board.getTarget(m)];
            if (histScore > 2000) reduction--;        // Very good history: reduce less
            if (histScore < -2000) reduction++;       // Very bad history: reduce more

            // Clamp the reduction to valid range
            reduction = std::clamp(reduction, 0, std::max(1, depth - 2));
            reducedDepth = std::max(1, newDepth - reduction);
        }

        int score;
        if (i == 0) {
            // First move maintains the PV status of the parent
            score = -alphaBeta(board, -beta, -alpha, newDepth, ply + 1, isPvNode);
        } else {
            // Subsequent moves are searched as non-PV nodes with reduced depth
            score = -alphaBeta(board, -alpha - 1, -alpha, reducedDepth, ply + 1, false);
            if (score > alpha && score < beta) {
                // If this move is better than we thought, re-search as PV
                score = -alphaBeta(board, -beta, -alpha, newDepth, ply + 1, true);
            }
        }
        
        board.unMakeMove(m);

        if (stop.load(std::memory_order_relaxed)) return 0;

        if (score >= beta) {
            if (!isCapture) {
                if (m != killerMoves[ply][0]) {
                    killerMoves[ply][1] = killerMoves[ply][0]; // Siirretään vanha kakkoseksi
                    killerMoves[ply][0] = m;      // Uusi ykköseksi
                }
                // Update History Heuristic
                // Reward is depth squared: deeper searches provide more reliable "good" moves
                int side = board.getSideToMove();
                int from = board.getSource(m);
                int to = board.getTarget(m);
                
                updateHistory(side, from, to, depth, 1);
                // 2. Malus for all quiet moves searched before this one
                for (int j = 0; j < i; j++) {
                    Move prevMove = moves.moves[j];
                    updateHistory(side, board.getSource(prevMove), board.getTarget(prevMove), depth, -1);
                }
            }
            int scoreToStore = toTTScore(beta, ply);
            tt.store(board.getHash(), scoreToStore, depth, TranspositionTable::BETA, m);
            return beta; 
        }
        if (score > alpha) {
            alpha = score;
            localBestMove = m;
        }
    }
    
    int finalScoreToStore = toTTScore(alpha, ply);

    if (alpha > originalAlpha) {
        tt.store(board.getHash(), finalScoreToStore, depth, TranspositionTable::EXACT, localBestMove);
    } else {
        tt.store(board.getHash(), finalScoreToStore, depth, TranspositionTable::ALPHA, 0);
    }

    return alpha;
}

int Search::quiescence(Board &board, int alpha, int beta, int ply)
{
    checkTime();
    if (stop.load(std::memory_order_relaxed)) return 0;

    localNodes++;
    globalNodes.fetch_add(1, std::memory_order_relaxed);
    bool inCheck = isInCheck(board);
    int stand_pat = -INF;
    if (!inCheck) {
        stand_pat = Evaluation::evaluate(board);
        if (board.getSideToMove() == BLACK) stand_pat = -stand_pat;

        if (stand_pat >= beta)
            return beta;
        if (alpha < stand_pat)
            alpha = stand_pat;
    }

    Board::MoveList moves = inCheck
        ? board.getLegalMoves(board.generateMoves())
        : board.getLegalMoves(board.generateMoves(true));

    // Terminal detection at horizon: if we're in check and have no legal evasions, it's mate.
    // If we're not in check and have no captures, it's a quiet position (stand pat already handled).
    if (moves.count == 0) {
        if (inCheck) return -INF + ply;
        return alpha;
    }
    sortMoves(board, moves, ply);

    for (int i = 0; i < moves.count; i++)
    {
        Move m = moves.moves[i];
        
        board.makeMove(m);

        int score = -quiescence(board, -beta, -alpha, ply + 1);
        
        if (score >= beta) {
            board.unMakeMove(m);
            return beta;
        }
        if (score > alpha) {
            alpha = score;
        }
        board.unMakeMove(m);
    }

#if ENABLE_QUIET_CHECKS_QSEARCH
    // Quiet checks / quiet promotions in quiescence (limited)
    // Without this, evaluation can oscillate badly with depth parity on forcing check-sac lines.
    // Keep it limited to avoid a huge qsearch explosion.
    if (!inCheck && ply < 4) {
        Board::MoveList allMoves = board.getLegalMoves(board.generateMoves());
        sortMoves(board, allMoves, ply);

        int searched = 0;
        constexpr int MAX_QUIET_CHECKS = 8;

        for (int i = 0; i < allMoves.count && searched < MAX_QUIET_CHECKS; i++) {
            Move m = allMoves.moves[i];
            int flag = board.getFlag(m);
            bool isCapture = (flag == CAPTURE || flag == EN_PASSANT || flag == PROMOTION_CAPTURE);
            bool isPromotion = (flag == PROMOTION);
            if (isCapture) continue;

            board.makeMove(m);
            bool givesCheck = isInCheck(board);

            if (givesCheck || isPromotion) {
                int score = -quiescence(board, -beta, -alpha, ply + 1);
                if (score >= beta) {
                    board.unMakeMove(m);
                    return beta;
                }
                if (score > alpha) {
                    alpha = score;
                }
                searched++;
            }

            board.unMakeMove(m);
        }
    }
#endif

    return alpha;
}

void Search::clearKillers() {
    for (int i = 0; i < MAX_DEPTH; i++) {
        killerMoves[i][0] = killerMoves[i][1] = 0;
    }
}

void Search::clearHistory() {
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < 64; i++)
            for (int j = 0; j < 64; j++)
                historyTable[s][i][j] = 0;
}

void Search::updateHistory(int side, int from, int to, int depth, int bonus) {
    // bonus is positive for a 'good' move, negative for a 'bad' move
    int delta = bonus * (depth * depth); 
    int& current = historyTable[side][from][to];
    
    // This is essentially: Value += Change - (Value * Gravity)
    // The compiler turns the / 16384 into >> 14.
    current += delta - (current * std::abs(delta) / HISTORY_MAX);
}