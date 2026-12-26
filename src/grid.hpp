#pragma once

#include <string>
#include <vector>

struct GridPoint {
    float x = 0, y = 0;
};

struct GridBox {
    float x = 0, y = 0, rot = 0, sx = 0, sy = 0;
    int level = 1; // 1 = U1 square, 2 = U2 rectangle at 1:2
};

struct GridTune {
    int splitEvery = 0; // skip merging one pair in this many; 0 always merges
    bool vary = true;
};

extern GridTune g_grid;

// Cover a polygon with touching U1 squares and U2 1:2 rectangles.
// The outline is tested in the grid frame, then each box is rotated back by rotOffset.
bool boxesFromPolygon(const std::vector<GridPoint>& polygon, float rotOffset, float block,
                      const std::string& seed, std::vector<GridBox>& boxes);
bool boxesFromPolygon(const std::vector<GridPoint>& polygon, float rotOffset, float block,
                      const std::string& seed, std::vector<GridBox>& boxes, const GridTune& tune);
// Each group is up to three boxes that touch. A leftover of one or two stays its own group.
std::vector<std::vector<int>> groupTouchingBoxes(const std::vector<GridBox>& boxes, int groupSize = 3);
