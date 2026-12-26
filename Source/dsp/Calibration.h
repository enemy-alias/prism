#pragma once
// Level trim for every built-in sound, measured by tests/engine_test.cpp --calibrate
namespace prism { inline float calibration[5][9] = {
    { 0.5020f, 0.2868f, 0.3865f, 0.3439f, 0.5320f, 0.3141f, 0.3555f, 0.3427f, 1.0f },
    { 1.0732f, 1.1031f, 1.0501f, 1.0698f, 1.4925f, 0.5772f, 0.6159f, 0.5745f, 1.0f },
    { 0.2480f, 0.3079f, 0.4681f, 0.3337f, 0.2345f, 0.2694f, 0.6660f, 0.5491f, 1.0f },
    { 0.9280f, 0.4753f, 0.2876f, 0.3892f, 0.3090f, 0.9800f, 0.5405f, 2.0476f, 1.0f },
    { 0.4518f, 0.4187f, 0.4450f, 0.4368f, 0.4424f, 0.4174f, 0.3438f, 0.5055f, 1.0f },
}; }
