#pragma once

#include "../visitors/params/BodyStateVisitor.h"
#include <string>
#include <vector>

struct SavedBody {
    size_t id;
    size_t parent;
    std::string name;
    BodyParameters parameters;
};

struct SceneState {
    std::vector<SavedBody> bodies;
    std::vector<float> lightColor{1.0f, 1.0f, 1.0f, 1.0f};
    double keplerConstant = 0.05;
};
