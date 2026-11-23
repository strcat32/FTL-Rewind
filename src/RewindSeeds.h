#pragma once

#include "Global.h"

#include <random>
#include <string>

// Seeded runs (RewindSeeds.cpp).
// From FTL: Hyperspace (src/game/Gameplay/World/Seeds.h, commit 1b05a07a), GPL-3.0-or-later.

// The hangar's seed box: the seed a run starts with, typed in (custom) or empty (a seed drawn for the run).
class SeedInputBox
{
public:
    static bool seedsEnabled;
    static bool seedsAllowUnlocks;        // a typed seed's run may unlock ships (no)
    static bool seedsAllowAchievements;   // and earn achievements (no)
    static Pointf drawLocation;
    static float width;
    static float height;
    static bool firstClick;
    static TextInput *seedInput;
    static std::string prompt;
};

// The seeds of a run's sectors: the run's seed, and how often the engine was drawn from.
class SeededRng
{
    std::mt19937 engine;

public:
    unsigned int seed;
    int counter;
    unsigned int current;

    explicit SeededRng(unsigned int s) { reset(s); }

    // As it was after `count` draws. (Hyperspace's discarded `count` before the last draw, one too many from two on:
    // a run loaded at a checkpoint got other sectors than the same run never loaded. Since Rewind 0.6 it is exact.)
    void Restore(unsigned int s, int count)
    {
        reset(s);
        counter = count;
        if (counter >= 1)
        {
            engine.discard(counter - 1);
            current = engine();
        }
    }

    unsigned int operator()()
    {
        counter++;
        current = engine();
        return current;
    }

    void reset(unsigned int s)
    {
        seed = s;
        counter = 0;
        engine.seed(seed);
        current = seed;
    }
};

extern SeededRng worldRng;
extern SeededRng secretRng;

// A seed for a new run without a typed one.
unsigned int SeededRandom32();
