#ifndef GABE_TREE_SHARED_H
#define GABE_TREE_SHARED_H
#pragma once

#include "cbase.h"

#define GABE_TREE_MAX_AGE       100.0f
#define GABE_TREE_MAX_HEIGHT    768.0f
#define GABE_TREE_MAX_BRANCHES  128
#define GABE_TREE_TRUNK_SIDES   8
#define GABE_TREE_BRANCH_SIDES  6

struct GabeTreeBranch_t
{
    Vector vecStart;
    Vector vecEnd;

    float flStartRadius;
    float flEndRadius;

    int iGeneration;
};

#endif