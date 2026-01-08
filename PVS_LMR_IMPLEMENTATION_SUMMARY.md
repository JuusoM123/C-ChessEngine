# PVS and LMR Enhancement Implementation Summary

## Overview
Successfully implemented advanced PVS (Principal Variation Search) and LMR (Late Move Reduction) improvements to the chess engine. The implementation adds PV node tracking throughout the search tree and uses a more sophisticated LMR lookup table with context-aware reduction refinement.

## Changes Made

### 1. **Added LMR Lookup Table** (`Search.cpp`)
- Added a 64×64 `lmrTable` with precomputed reductions indexed by `[depth][moveIndex]`
- Provides smoother, more reliable reduction values based on research from the chess engine community
- Replaces the logarithmic calculation approach with table lookups for better performance

### 2. **Updated Function Signature** (`Search.h` and `Search.cpp`)
```cpp
// Before:
int alphaBeta(Board &board, int alpha, int beta, int depth, int ply);

// After:
int alphaBeta(Board &board, int alpha, int beta, int depth, int ply, bool isPvNode = true);
```
- Added `isPvNode` parameter to track whether we're on the best path (Principal Variation)
- Default value of `true` maintains backward compatibility

### 3. **Root Search Enhancement** (`Search.cpp`)
Updated the iterative deepening loop to pass `isPvNode` flags:
- **First move at root**: `isPvNode = true` (expected to be best)
- **Subsequent moves**: `isPvNode = false` initially
- **Promising moves**: Re-searched as `isPvNode = true` if they beat alpha

```cpp
if (i == 0) {
    // Root is always PV
    score = -alphaBeta(board, -beta, -rootAlpha, depth - 1, ply + 1, true);
} else {
    // Root PVS: null-window first with isPvNode=false
    score = -alphaBeta(board, -rootAlpha - 1, -rootAlpha, depth - 1, ply + 1, false);
    if (score > rootAlpha) {
        // Re-search as PV if it beat alpha
        score = -alphaBeta(board, -beta, -rootAlpha, depth - 1, ply + 1, true);
    }
}
```

### 4. **Enhanced LMR Reduction Logic** (`Search.cpp`)
Replaced the logarithmic reduction calculation with table-based approach:

```cpp
if (depth >= 3 && i >= 1 && !isCapture && !isPromotion && !inCheck) {
    // Get base reduction from LMR table
    int reduction = lmrTable[std::min(depth, 63)][std::min(i, 63)];

    // Get history score for this move
    int histScore = historyTable[side][board.getSource(m)][board.getTarget(m)];

    // Refine reduction based on context
    if (histScore > 0) reduction--;           // Good history: reduce less
    if (histScore < -1000) reduction++;       // Bad history: reduce more
    if (!isPvNode) reduction++;               // Non-PV nodes: be more aggressive

    // Clamp the reduction to valid range
    reduction = std::clamp(reduction, 0, depth - 2);

    reducedDepth = newDepth - reduction;
}
```

### 5. **PVS-Aware Move Ordering** (`Search.cpp`)
Updated move search logic to properly track PV nodes:

```cpp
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
```

## Benefits

### Risk Management in the Search Tree
- **PV Nodes (isPvNode=true)**: Conservative reduction strategy. These are the "main line" moves where missing a tactic changes the entire evaluation.
- **Non-PV Nodes (isPvNode=false)**: Aggressive reduction strategy. These are moves already assumed to be inferior, so more aggressive pruning is justified.

### Improved Move Reduction
- **Table-based LMR**: Provides well-tuned reduction values without logarithmic overhead
- **History-aware adjustments**: 
  - Moves with good history are reduced less (more likely to be good)
  - Moves with poor history are reduced more (more likely to be bad)
- **PV-aware adjustments**: Non-PV nodes get an extra reduction since they're less critical

### Better Search Efficiency
- Null-window searches for non-PV moves with reduced depth
- Full window re-searches only when necessary (when a sibling beats alpha)
- Aggressive pruning of unlikely moves in non-critical tree branches

## Technical Details

### History Score Thresholds
- `histScore > 0`: Move has been successful before → reduce less
- `histScore < -1000`: Move has failed badly → reduce more
- Neutral range (-1000 to 0): No adjustment to base reduction

### Reduction Bounds
- Minimum reduction: 0 (no reduction)
- Maximum reduction: `depth - 2` (ensures we don't drop below 1 ply)
- LMR table bounds: Values clamped to [0, 63] for both depth and move index

### Files Modified
1. **Search.h** - Updated function signature
2. **Search.cpp** - Added LMR table, updated root search, enhanced LMR logic, updated move search

## Compilation Status
✅ **Successfully compiled** with no errors or warnings

## Expected Impact
- Improved search efficiency by better identification of worthless moves
- More accurate evaluation of the principal line
- Faster convergence to good moves
- Better performance on both quiet and tactical positions
